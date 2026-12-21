"""qemu_smoke.py -- boots MS-DOS 6.22 in QEMU and drives r2r/msdos/FUJIBLF5.EXE end to end:
  local FujiBlogger server (../server, uv) with a test API key and two seeded posts
  <- the fujinet-nio POSIX build (fujibus-tcp), QEMU's COM1 connected to its TCP port
  <- FUJINET.SYS (NIO) <- FUJIBLF5.EXE, on a copy of a 1.44 MB MS-DOS boot floppy.

Checks, as support/model4/mame_smoke.py: configuration (URL and key typed in, saved in the FujiNet's
appkeys), the post list, reading a post, writing a new one in the editor and saving it, editing,
publishing and deleting it, stats, Network Status (ping and key), quit, and that a second start reads
the saved settings back. And for DOS: the CP437 frame, Ctrl+C and Ctrl+Break at the main menu, the
video mode put back on quit, and Network Status with the FujiNet stopped. Then FUJIBLOG.EXE (its own
COM1 driver) lists the posts on a second copy of the floppy with no FUJINET.SYS in CONFIG.SYS.
Finally the memory each EXE needs, with DOS (and the driver) as CHKDSK reports it.

Run by `make msdos-smoke` from client/. Needs qemu-system-i386, uv, mtools and:
  DOS_FLOPPY  an MS-DOS 6.22 1.44 MB boot floppy whose CONFIG.SYS loads FUJINET.SYS on COM1
              (default ~/dev/fujinet-nio-workspace/build/msdos622-fujinet-boot.img; only copied)
  NIO_BIN     default ~/dev/fujinet-nio-workspace/repos/fujinet-nio/build/fujibus-tcp-debug/fujinet-nio
Exits 77 ("skipped") when one is missing, non-zero on the first failed check."""
import json, os, re, secrets, shutil, socket, subprocess, sys, tempfile, time, traceback, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
CLIENT = os.path.dirname(os.path.dirname(HERE))
SERVER = os.path.join(CLIENT, "..", "server")
OUT = os.path.join(CLIENT, "r2r", "msdos")
WS = os.path.expanduser(os.environ.get("NIO_WORKSPACE", "~/dev/fujinet-nio-workspace"))
FLOPPY = os.path.expanduser(os.environ.get("DOS_FLOPPY", os.path.join(WS, "build", "msdos622-fujinet-boot.img")))
NIO = os.path.expanduser(os.environ.get("NIO_BIN", os.path.join(WS, "repos", "fujinet-nio", "build",
                                                                "fujibus-tcp-debug", "fujinet-nio")))
QEMU = "qemu-system-i386"
KEY = "dos-smoke-key"
PROMPT = "A:\\>"
# Seconds for "FujiNet not answering": FUJINET.SYS waits its default 15 s three times (F5), and
# fujinet-nio-lib's stream transport retries on the serial path (about 55 s measured)
STOPPED_LIMIT = 60


def tool(name):
    """name on PATH, or in ~/.local/bin (where mtools may be), or None"""
    return shutil.which(name) or shutil.which(name, path=os.path.expanduser("~/.local/bin"))


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def wait_port(port, timeout=30):
    end = time.time() + timeout
    while time.time() < end:
        try:
            socket.create_connection(("127.0.0.1", port), 1).close()
            return
        except OSError:
            time.sleep(0.2)
    raise TimeoutError("nothing listening on port %d" % port)


def wait_http(url, timeout=30):
    end = time.time() + timeout
    while time.time() < end:
        try:
            return urllib.request.urlopen(url, timeout=2).read()
        except OSError:
            time.sleep(0.5)
    raise TimeoutError(url)


# A body of several SLICE (480-character) requests, with a line to wrap and a non-ASCII character
LONG_BODY = ("# A long post\n\n"
             + "".join("Line %02d: caf\u00e9 au lait on an MS-DOS PC.\n" % i for i in range(1, 31))
             + "\n" + " ".join("word%03d" % i for i in range(40)) + "\n\nTHE END\n")


def put_post(base, title, published, markdown="# hi"):
    body = json.dumps({"title": title, "markdown_body": markdown, "category": "retro", "published": published}).encode()
    req = urllib.request.Request(base + "/api/posts?key=" + KEY, data=body, method="PUT")
    return json.loads(urllib.request.urlopen(req).read())


class FujiNet:
    """fujinet-nio in a run directory of its own (its appkeys in <run>/fujinet-data), listening for
    QEMU's COM1 on a TCP port, as fujinet-qemu-msdos's run-qemu-nio starts it"""

    def __init__(self, tmp):
        self.run = os.path.join(tmp, "fujinet")
        self.port = free_port()
        os.makedirs(os.path.join(self.run, "fujinet-data"))
        with open(os.path.join(self.run, "fujinet-data", "fujinet.yaml"), "w") as f:
            f.write('channel:\n  tcp_host: "127.0.0.1"\n  tcp_port: %d\n' % self.port)
        self.log = open(os.path.join(tmp, "fujinet.log"), "a")
        self.proc = None

    def start(self):
        self.proc = subprocess.Popen([NIO], cwd=self.run, stdout=self.log, stderr=subprocess.STDOUT)
        wait_port(self.port)

    def stop(self):
        if self.proc:
            self.proc.terminate()
            try:
                self.proc.wait(10)
            except subprocess.TimeoutExpired:
                self.proc.kill()
                self.proc.wait()
            self.proc = None


# QEMU key names for the characters the test types
KEYS = {" ": "spc", "\n": "ret", ".": "dot", ",": "comma", "-": "minus", "/": "slash", "\\": "backslash",
        "=": "equal", ":": "shift-semicolon", "#": "shift-3", "(": "shift-9", ")": "shift-0",
        "_": "shift-minus"}


class Qemu:
    """qemu-system-i386, headless, booted from a floppy, COM1 on the FujiNet's TCP port; keys go in
    and the screen comes out through the monitor socket"""

    def __init__(self, tmp, floppy, nio_port, name):
        self.tmp = tmp
        self.mon_path = os.path.join(tmp, name + ".mon")
        self.dump = os.path.join(tmp, name + ".vram")
        log = open(os.path.join(tmp, name + ".qemu.log"), "w")
        self.proc = subprocess.Popen(
            [QEMU, "-m", "16", "-display", "none", "-drive", "file=%s,format=raw,if=floppy" % floppy, "-boot", "a",
             "-chardev", "socket,id=fujinet,host=127.0.0.1,port=%d,reconnect-ms=1000" % nio_port,
             "-serial", "chardev:fujinet", "-qmp", "unix:%s,server,nowait" % self.mon_path],
            stdout=log, stderr=subprocess.STDOUT)
        end = time.time() + 20
        while True:
            try:
                self.sock = socket.socket(socket.AF_UNIX)
                self.sock.connect(self.mon_path)
                break
            except OSError:
                if time.time() > end or self.proc.poll() is not None:
                    raise AssertionError("QEMU did not start; see %s.qemu.log" % name)
                time.sleep(0.2)
        self.sock.settimeout(30)
        self.buf = b""
        self._reply()                                   # the greeting
        self.qmp("qmp_capabilities")

    def _reply(self):
        """The next QMP message that is not an event"""
        while True:
            while b"\n" not in self.buf:
                chunk = self.sock.recv(65536)
                if not chunk:
                    raise AssertionError("QEMU's monitor closed")
                self.buf += chunk
            line, self.buf = self.buf.split(b"\n", 1)
            msg = json.loads(line)
            if "event" not in msg:
                return msg

    def qmp(self, command, **args):
        self.sock.sendall(json.dumps({"execute": command, "arguments": args}).encode() + b"\n")
        msg = self._reply()
        if "error" in msg:
            raise AssertionError("QEMU %s: %s" % (command, msg["error"]))
        return msg.get("return")

    def cmd(self, line):
        """A human monitor command (sendkey, xp)"""
        return self.qmp("human-monitor-command", **{"command-line": line})

    def key(self, name, gap=0.05):
        self.cmd("sendkey " + name)
        time.sleep(gap)

    def type(self, text, gap=0.05):
        for ch in text:
            if ch in KEYS:
                k = KEYS[ch]
            elif ch.isalpha():
                k = ("shift-" + ch.lower()) if ch.isupper() else ch
            elif ch.isdigit():
                k = ch
            else:
                raise ValueError("no QEMU key for %r" % ch)
            self.key(k, gap)

    def vram(self):
        """The 80x25 text page at B800:0000: 2000 (character, attribute) pairs"""
        self.qmp("pmemsave", val=0xB8000, size=4000, filename=self.dump)
        with open(self.dump, "rb") as f:
            return f.read()

    def rows(self):
        chars = self.vram()[0::2]
        return [chars[r * 80:(r + 1) * 80].decode("cp437") for r in range(25)]

    def screen(self):
        return "\n".join(self.rows())

    def byte(self, addr):
        self.qmp("pmemsave", val=addr, size=1, filename=self.dump)
        with open(self.dump, "rb") as f:
            return f.read()[0]

    def wait_for(self, text, timeout=60):
        end = time.time() + timeout
        while time.time() < end:
            if text in self.screen():
                return
            time.sleep(0.3)
        raise AssertionError("no %r; screen was:\n%s" % (text, self.screen()))

    def stop(self):
        try:
            self.qmp("quit")
        except (OSError, AssertionError):
            pass
        try:
            self.proc.wait(10)
        except subprocess.TimeoutExpired:
            self.proc.kill()


def check(q, text, timeout=60):
    q.wait_for(text, timeout)
    print("  ok:", text)


def inner(row):
    """A screen row inside the frame's sides"""
    return row[1:79]


def check_row(q, text, timeout=60):
    """Waits for a row, inside the frame, that is exactly text (once stripped)."""
    end = time.time() + timeout
    while time.time() < end:
        if any(inner(r).strip() == text for r in q.rows()):
            print("  ok: row", repr(text))
            return
        time.sleep(0.3)
    raise AssertionError("no row %r; screen was:\n%s" % (text, q.screen()))


def menu(q, key):
    """Chooses a main menu item once the menu is reading keys (its key help is drawn)."""
    check(q, "1-8 / Q")
    q.type(key)


def dos(q, command, expect=PROMPT, timeout=30):
    """Runs a command at the DOS prompt"""
    q.wait_for(PROMPT, timeout)
    q.type(command + "\n")
    if expect:
        q.wait_for(expect, timeout)


def fujinet_stopped(q, fn, limit=STOPPED_LIMIT):
    """From the main menu: Network Status -> Test with fujinet-nio stopped must say the FujiNet is not
    answering within limit seconds, and Esc must still lead back to the menu. Starts it again."""
    print("network status with the FujiNet stopped")
    menu(q, "7")
    check(q, "T: test the server")
    fn.stop()
    start = time.time()
    q.type("t")
    try:
        q.wait_for("FujiNet not answering", limit)
    except AssertionError:
        # how long the test took, and what it left on the status row
        q.wait_for("Press any key.", 300)
        raise AssertionError("no \"FujiNet not answering\" within %d s; the test ended after %.0f s with the "
                             "status row %r; screen was:\n%s"
                             % (limit, time.time() - start, inner(q.rows()[23]).strip(), q.screen()))
    print("  ok: FujiNet not answering, in %.1f s" % (time.time() - start))
    check(q, "Press any key.")
    q.key("spc")
    check(q, "T: test the server")
    q.key("esc")
    check(q, "MAIN MENU")
    fn.start()
    time.sleep(3)                                     # QEMU connects again within a second


def make_floppy(tmp, name, exe, driver, mt):
    """A copy of DOS_FLOPPY with exe on it, and with or without FUJINET.SYS in CONFIG.SYS"""
    img = os.path.join(tmp, name)
    shutil.copyfile(FLOPPY, img)
    subprocess.run([mt["mcopy"], "-i", img, os.path.join(OUT, exe), "::" + exe], check=True)
    if not driver:
        cfg = subprocess.run([mt["mtype"], "-i", img, "::CONFIG.SYS"], check=True, capture_output=True).stdout
        lines = [l for l in cfg.split(b"\r\n") if b"FUJINET.SYS" not in l.upper()]
        path = os.path.join(tmp, "CONFIG.SYS")
        with open(path, "wb") as f:
            f.write(b"\r\n".join(lines))
        subprocess.run([mt["mcopy"], "-o", "-i", img, path, "::CONFIG.SYS"], check=True)
    return img


def dos_free(q):
    """Conventional memory as CHKDSK reports it, (total, free) in bytes (the floppy has no MEM)"""
    dos(q, "CLS")
    dos(q, "CHKDSK", "bytes free")
    q.wait_for(PROMPT)
    m = re.search(r"([\d,]+) total bytes memory\s+([\d,]+) bytes free", " ".join(q.screen().split()))
    assert m, q.screen()
    return [int(g.replace(",", "")) for g in m.groups()]


def memreq(exe):
    out = subprocess.run([sys.executable, os.path.join(HERE, "memreq.py"), os.path.join(OUT, exe)],
                         check=True, capture_output=True, text=True).stdout.strip()
    kb = float(re.search(r"= ([\d.]+) KB", out).group(1))
    return out, kb


def skip(why):
    print("skipped:", why)
    return 77


def main():
    mt = {n: tool(n) for n in ("mcopy", "mtype")}
    if not os.path.isfile(FLOPPY):
        return skip("DOS_FLOPPY %s not found (an MS-DOS 6.22 boot floppy loading FUJINET.SYS)" % FLOPPY)
    if not os.access(NIO, os.X_OK):
        return skip("NIO_BIN %s not found (fujinet-nio's fujibus-tcp-debug build)" % NIO)
    if not tool(QEMU):
        return skip(QEMU + " not found")
    if not all(mt.values()):
        return skip("mtools (mcopy, mtype) not found")

    tmp = tempfile.mkdtemp(prefix="fbdos-smoke-")
    port = free_port()
    base = "http://127.0.0.1:%d" % port
    env = dict(os.environ, API_KEY=KEY, JWT_SECRET=secrets.token_hex(32), DATA_DIR=os.path.join(tmp, "data"),
               API_KEY_PATH=os.path.join(tmp, "apikey"))
    procs, q, fn = [], None, None
    try:
        slog = open(os.path.join(tmp, "server.log"), "w")
        procs.append(subprocess.Popen(["uv", "run", "uvicorn", "app.main:app", "--host", "127.0.0.1", "--port", str(port)],
                                      cwd=SERVER, env=env, stdout=slog, stderr=subprocess.STDOUT))
        wait_http(base + "/api/ping", 60)
        put_post(base, "Hello from an MS-DOS PC", True, LONG_BODY)
        put_post(base, "A draft", False)

        fn = FujiNet(tmp)
        fn.start()
        q = Qemu(tmp, make_floppy(tmp, "f5.img", "FUJIBLF5.EXE", True, mt), fn.port, "f5")
        check(q, PROMPT, 60)
        dos_f5 = dos_free(q)
        q.type("REM")                                     # ctrl-pause is Ctrl+Break: DOS cancels the line
        q.key("ctrl-pause")
        check(q, "REM^C")
        dos(q, "CLS")
        mode_before = q.byte(0x449)

        print("first start (FUJIBLF5.EXE, FUJINET.SYS)")
        dos(q, "FUJIBLF5", None)
        check(q, "MAIN MENU")
        check(q, "fujiblogger.example.com")              # nothing saved yet: the default URL
        assert q.vram()[0] == 0xC9, q.screen()
        print("  ok: row 0 col 0 is C9 (the CP437 frame)")

        print("Ctrl+C and Ctrl+Break at the main menu")
        q.key("ctrl-c")
        q.key("ctrl-pause")
        time.sleep(2)
        check(q, "1-8 / Q")
        check(q, "MAIN MENU")
        assert PROMPT not in q.screen(), q.screen()

        print("configuration")
        menu(q, "8")
        check(q, "CONFIGURATION")
        q.key("ret")
        check(q, "Ctrl+Y: clear")
        q.key("ctrl-y")                                   # clear the field
        q.type(base + "\n")
        check(q, "Saved.")
        q.key("spc")

        print("no API key yet: the server refuses the post list")
        check(q, "Up/Down: choose")
        q.key("esc")
        check(q, "MAIN MENU")
        menu(q, "1")
        check(q, "Could not load posts: check the API key")
        q.key("spc")
        check(q, "MAIN MENU")
        menu(q, "8")
        check(q, "CONFIGURATION")
        q.key("down")
        q.key("ret")
        check(q, "Ctrl+Y: clear")
        q.type(KEY + "\n")
        check(q, "Saved.")
        q.key("spc")
        check(q, "Up/Down: choose")
        q.key("esc")
        check(q, "Server:")
        check(q, base)

        print("post list")
        menu(q, "1")
        check(q, "2 posts")
        check(q, "* Hello from an MS-DOS PC")
        check(q, "  A draft")
        assert q.vram()[0] == 0xC9, q.screen()
        print("  ok: row 0 col 0 of the list is C9")

        print("view post")
        q.key("down")                                     # newest first: the draft, then the long post
        q.key("ret")
        check(q, "VIEW POST")
        check(q, "Line 01: caf\u00e9 au lait on an MS-DOS PC.")   # é is CP437 82h
        check(q, "Lines 1-18 of")
        for _ in range(3):
            q.key("pgdn", 0.5)
        check(q, "THE END")
        rows = q.rows()
        screen = "\n".join(rows)
        assert "Lines 23-40 of 40" in screen, screen      # 30 lines, the wrapped paragraph and THE END
        assert inner(rows[15]).startswith("word000 ") and inner(rows[19]).strip() == "word036 word037 word038 word039", screen
        q.key("esc")
        check(q, "Enter: read")
        q.key("esc")

        print("new post")
        menu(q, "2")
        check(q, "NEW POST")
        check(q, "Enter: next")
        q.type("From DOS\n")
        q.type("retro\n")
        check(q, "F2: save")
        q.type("# From DOS\n\n")
        check(q, "# From DOS")
        para = ""
        for i in range(1, 23):                            # 660 characters: two /append requests
            part = "Typed on an MS-DOS PC, part %02d. " % i
            para += part
            q.type(part)
            if i % 2 == 0:
                check(q, "part %02d." % i, 60)
        q.type("\nTeh end.")
        check_row(q, "Teh end.")
        for _ in range(5):                                # back to just after "Teh"
            q.key("left")
        q.key("backspace")                                # delete back twice: "T end."
        q.key("backspace")
        check_row(q, "T end.")
        q.type("he")                                      # "The end."
        check_row(q, "The end.")
        q.key("home")                                     # start of the line, then Del: "he end."
        q.key("delete")
        check_row(q, "he end.")
        q.type("T")
        check_row(q, "The end.")
        q.key("f2")
        check(q, "Saved as a draft", 120)
        q.key("ret")
        check(q, "MAIN MENU")
        expected = "# From DOS\n\n" + para + "\nThe end."

        def server_post(title):
            posts = json.loads(urllib.request.urlopen(base + "/api/posts/summaries?key=" + KEY).read())
            found = [p for p in posts if p["title"] == title]
            return found[0] if found else None

        mine = server_post("From DOS")
        assert mine and not mine["published"], mine
        got = urllib.request.urlopen(base + "/api/posts/%s/body" % mine["id"]).read().decode()
        assert got == expected, (got, expected)
        print("  ok: the server has the post as typed (%d bytes)" % len(got))

        def selected_row(text, timeout=30):
            end = time.time() + timeout
            while time.time() < end:
                # the list marks the selected row with CP437 10h
                rows = [inner(r) for r in q.rows() if inner(r).startswith("\x10")]
                if rows and text in rows[0]:
                    return
                time.sleep(0.3)
            raise AssertionError("the selected post is not %r; screen was:\n%s" % (text, q.screen()))

        print("edit post")
        menu(q, "3")
        check(q, "Enter: edit")
        selected_row("From DOS")                          # the newest post is first
        q.key("ret")
        check(q, "EDIT POST")
        check(q, "Esc: cancel")                           # the form, once the post has loaded
        q.type(" (edited)\n")                             # added to the end of the title
        q.key("ret")                                      # the category as it was
        check(q, "F2: save")
        q.type("Edited. ")                                # at the start of the text
        check(q, "Edited. # From DOS")
        q.key("f2")
        check(q, "Saved. Press any key", 120)
        q.key("spc")
        check(q, "From DOS (edited)")
        post = server_post("From DOS (edited)")
        assert post, "the edited title is not on the server"
        got = urllib.request.urlopen(base + "/api/posts/%s/body" % post["id"]).read().decode()
        assert got == "Edited. " + expected, got
        print("  ok: the server has the edited title and text")

        print("publish")
        check(q, "Enter: edit")
        selected_row("From DOS (edited)")
        q.type("p")
        check(q, "Published.")
        selected_row("* From DOS (edited)")
        assert server_post("From DOS (edited)")["published"], "not published on the server"
        print("  ok: published on the server")

        print("delete")
        q.type("d")
        check(q, "Y/N")
        q.type("y")
        check(q, "2 posts")
        assert server_post("From DOS (edited)") is None, "still on the server"
        print("  ok: gone from the server")
        q.key("esc")

        print("stats")
        menu(q, "6")
        check(q, "Posts: 2   Categories: 1")
        check(q, "retro")
        check(q, "Posts in")
        q.key("esc")
        check(q, "MAIN MENU")

        print("network status")
        menu(q, "7")
        check(q, "T: test the server")                    # the footer, drawn last
        q.type("t")
        check(q, "accepted")
        assert "GET /api/ping ... OK" in q.screen(), q.screen()
        q.key("spc")
        check(q, "T: test the server")
        q.key("esc")
        check(q, "MAIN MENU")

        print("quit and start again: settings come back from the FujiNet")
        menu(q, "q")
        check(q, PROMPT)
        mode_after = q.byte(0x449)
        assert mode_after == mode_before, "video mode %02X before, %02X after" % (mode_before, mode_after)
        print("  ok: video mode %02Xh before and after" % mode_after)
        dos(q, "FUJIBLF5", None)
        check(q, "MAIN MENU")
        check(q, base)
        menu(q, "1")
        check(q, "* Hello from an MS-DOS PC")
        q.key("esc")
        fujinet_stopped(q, fn)
        menu(q, "q")
        check(q, PROMPT)
        q.stop()
        q = None

        print("FUJIBLOG.EXE (its own COM1 driver, no FUJINET.SYS)")
        q = Qemu(tmp, make_floppy(tmp, "serial.img", "FUJIBLOG.EXE", False, mt), fn.port, "serial")
        check(q, PROMPT, 60)
        dos_only = dos_free(q)
        dos(q, "CLS")
        dos(q, "FUJIBLOG", None)
        check(q, "MAIN MENU")
        check(q, base)                                    # the settings saved through FUJINET.SYS
        menu(q, "1")
        check(q, "2 posts")
        check(q, "* Hello from an MS-DOS PC")
        q.key("esc")
        fujinet_stopped(q, fn)
        menu(q, "q")
        check(q, PROMPT)
        q.stop()
        q = None

        print("memory (ideal: DOS, driver and program within 256 KB)")
        for exe, free, what in (("FUJIBLF5.EXE", dos_f5, "DOS 6.22 + FUJINET.SYS"),
                                ("FUJIBLOG.EXE", dos_only, "DOS 6.22")):
            line, kb = memreq(exe)
            taken = (free[0] - free[1]) / 1024
            print("  %s: %s" % (exe, line))
            print("  %s: %s takes %.1f KB (CHKDSK: %d of %d bytes free); with %s %.1f KB of 256 KB"
                  % (exe, what, taken, free[1], free[0], exe, taken + kb))
        print("SMOKE OK")
        return 0
    except Exception as e:
        if not isinstance(e, (TimeoutError, AssertionError)):
            traceback.print_exc()
        print("SMOKE FAILED:", e)
        print("logs in", tmp)
        tmp = None
        return 1
    finally:
        if q:
            q.stop()
        if fn:
            fn.stop()
        for p in procs:
            p.terminate()
        if tmp:
            shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
