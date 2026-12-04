"""mame_smoke.py -- boots r2r/model4[-fujinet]/FUJIBLOG.CMD on MAME's Model 4P and drives it end to end:
  local FujiBlogger server (../server, uv) with a test API key and two seeded posts
  <- a FujiNet on MAME's serial pty:
       FUJINET=nio (default)  the fujinet-nio POSIX build (fujibus-rs232), 19200 8O1
       FUJINET=fujinet        fujinet-firmware's PC build for RS-232, 19200 8N1
  <- FUJIBLOG/CMD under LS-DOS 6.3.1.

Checks: configuration (URL and key typed in, saved in the FujiNet's appkeys), the post list,
Network Status (ping and key), quit, and that a second start reads the saved settings back.

Run by `make model4-smoke [FUJINET=fujinet]` from client/. Needs mame, uv, and the
boot-trs80-4p checkout with its LS-DOS image and 4P ROMs (BOOT_4P, default
~/dev/fujinet-nio-workspace/external/boot-trs80-4p), and the FujiNet program:
  NIO_BIN  default ~/dev/fujinet-nio-workspace/repos/fujinet-nio/build/fujibus-rs232-debug/fujinet-nio
  FN_DIST  default ~/dev/fujinet-firmware/build/dist (fujinet, data/; built with FUJINET_TARGET=RS232)
Set MAME4P_WINDOW=1 to watch. Exits non-zero on the first failed check."""
import json, os, secrets, shutil, socket, subprocess, sys, tempfile, time, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
CLIENT = os.path.dirname(os.path.dirname(HERE))
SERVER = os.path.join(CLIENT, "..", "server")
FUJINET = os.environ.get("FUJINET", "nio")
WS = os.path.expanduser(os.environ.get("NIO_WORKSPACE", "~/dev/fujinet-nio-workspace"))
BOOT = os.environ.get("BOOT_4P", os.path.join(WS, "external", "boot-trs80-4p"))
NIO = os.environ.get("NIO_BIN", os.path.join(WS, "repos", "fujinet-nio", "build", "fujibus-rs232-debug", "fujinet-nio"))
FN_DIST = os.path.expanduser(os.environ.get("FN_DIST", "~/dev/fujinet-firmware/build/dist"))
KEY = "4p-smoke-key"

sys.path.insert(0, BOOT)
from tests.test_mame_config import TEST_DROP  # noqa: E402
from tests.test_mame_integration import BASE, ROMS  # noqa: E402
from tools.make_boot_image import make_boot_image  # noqa: E402
from tools.mame4p import HERE as MAME4P_DIR, Mame4P  # noqa: E402
from trs80 import dmk, lsdosfs  # noqa: E402


class Mame4PNoParity(Mame4P):
    """FujiNet's RS-232 firmware speaks 8N1; boot-trs80-4p's MAME script sets the pty to 8O1."""

    def command(self):
        with open(os.path.join(MAME4P_DIR, "mame4p.lua")) as f:
            lua = f.read()
        odd = 'setport("RS232_PARITY", 1)'
        assert odd in lua, "mame4p.lua no longer sets the parity as expected"
        path = os.path.join(self.tmp, "mame4p-8n1.lua")
        with open(path, "w") as f:
            f.write(lua.replace(odd, 'setport("RS232_PARITY", 0)'))
        return [path if a.endswith("mame4p.lua") else a for a in super().command()]


def start_fujinet(tmp, pty):
    """The FujiNet program on MAME's pty, in a run directory of its own."""
    run = os.path.join(tmp, "fujinet")
    log = open(os.path.join(tmp, "fujinet.log"), "w")
    if FUJINET == "nio":
        os.makedirs(run)
        return subprocess.Popen([NIO], cwd=run, env=dict(os.environ, FN_SERIAL_PORT=pty),
                                stdout=log, stderr=subprocess.STDOUT)
    shutil.copytree(FN_DIST, run)
    os.makedirs(os.path.join(run, "SD"), exist_ok=True)
    with open(os.path.join(run, "fnconfig.ini")) as f:
        ini = f.read()
    ini = ini.replace("[BOIP]\nenabled=1", "[BOIP]\nenabled=0")
    ini = ini.replace("[Serial]\nport=", "[Serial]\nport=%s\nbaud=19200" % pty)
    assert "port=%s" % pty in ini and "[BOIP]\nenabled=0" in ini, "unexpected fnconfig.ini layout"
    with open(os.path.join(run, "fnconfig.ini"), "w") as f:
        f.write(ini)
    return subprocess.Popen(["./fujinet", "-c", "fnconfig.ini", "-s", "SD"], cwd=run,
                            stdout=log, stderr=subprocess.STDOUT)


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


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
             + "".join("Line %02d: caf\u00e9 au lait on the Model 4P.\n" % i for i in range(1, 31))
             + "\n" + " ".join("word%03d" % i for i in range(40)) + "\n\nTHE END\n")


def put_post(base, title, published, markdown="# hi"):
    body = json.dumps({"title": title, "markdown_body": markdown, "category": "retro", "published": published}).encode()
    req = urllib.request.Request(base + "/api/posts?key=" + KEY, data=body, method="PUT")
    return json.loads(urllib.request.urlopen(req).read())


def check(mame, text, timeout=60):
    mame.wait_for(text, timeout)
    print("  ok:", text)


def main():
    tmp = tempfile.mkdtemp(prefix="fb4p-smoke-")
    port = free_port()
    base = "http://127.0.0.1:%d" % port
    env = dict(os.environ, API_KEY=KEY, JWT_SECRET=secrets.token_hex(32), DATA_DIR=os.path.join(tmp, "data"),
               API_KEY_PATH=os.path.join(tmp, "apikey"))
    procs, mame = [], None
    try:
        slog = open(os.path.join(tmp, "server.log"), "w")
        procs.append(subprocess.Popen(["uv", "run", "uvicorn", "app.main:app", "--host", "127.0.0.1", "--port", str(port)],
                                      cwd=SERVER, env=env, stdout=slog, stderr=subprocess.STDOUT))
        wait_http(base + "/api/ping", 60)
        put_post(base, "Hello from a Model 4P", True, LONG_BODY)
        put_post(base, "A draft", False)

        out = "model4" if FUJINET == "nio" else "model4-fujinet"
        with open(os.path.join(CLIENT, "r2r", out, "FUJIBLOG.CMD"), "rb") as f:
            cmd = f.read()
        disk = os.path.join(tmp, "boot.dmk")
        make_boot_image(BASE, disk, drop=TEST_DROP)
        with open(disk, "rb") as f:
            img = dmk.parse_dmk(f.read())
        img = lsdosfs.add_file(img, "FUJIBLOG/CMD", cmd)
        with open(disk, "wb") as f:
            f.write(img.to_bytes())

        mame = (Mame4P if FUJINET == "nio" else Mame4PNoParity)(ROMS, disk)
        mame.start()
        mame.wait_for("Date MM/DD/YY", 120)
        mame.type("01/02/26\n")
        mame.wait_for("Time HH:MM:SS", 30)
        mame.type("\n")
        mame.wait_for("LS-DOS Ready", 30)
        procs.append(start_fujinet(tmp, mame.pty))
        time.sleep(3)

        print("first start (%s)" % FUJINET)
        mame.type("FUJIBLOG\n")
        check(mame, "MAIN MENU")
        check(mame, "fujiblogger.example.com")             # nothing saved yet: the default URL

        print("configuration")
        mame.type("8")
        check(mame, "CONFIGURATION")
        mame.type("\n")
        time.sleep(1)
        mame.press("Left Shift+Left")                       # clear the field
        time.sleep(1)
        mame.type(base + "\n")
        check(mame, "Saved.")
        mame.type(" ")
        time.sleep(1)

        print("no API key yet: the server refuses the post list")
        mame.press("Break")
        check(mame, "MAIN MENU")
        mame.type("1")
        check(mame, "Could not load posts: check the API key")
        mame.type(" ")
        check(mame, "MAIN MENU")
        mame.type("8")
        check(mame, "CONFIGURATION")
        mame.press("Down")
        time.sleep(1)
        mame.type("\n")
        time.sleep(1)
        mame.type(KEY + "\n")
        check(mame, "Saved.")
        mame.type(" ")
        time.sleep(1)
        mame.press("Break")
        check(mame, "Server:")
        check(mame, base)

        print("post list")
        mame.type("1")
        check(mame, "2 posts")
        check(mame, "* Hello from a Model 4P")
        check(mame, "  A draft")

        print("view post")
        mame.press("Down")                                  # newest first: the draft, then the long post
        time.sleep(1)
        mame.type("\n")
        check(mame, "VIEW POST")
        check(mame, "Line 01: caf? au lait on the Model 4P.")   # é is not in the 4's character set
        check(mame, "Lines 1-18 of")
        for _ in range(3):
            mame.press("Left Shift+Down")
            time.sleep(2)
        check(mame, "THE END")
        screen = mame.screen()
        rows = screen.splitlines()
        assert "Lines 23-40 of 40" in screen, screen               # 30 lines, the wrapped paragraph and THE END
        assert " word000 " in rows[14] and rows[18].strip() == "word036 word037 word038 word039", screen
        assert all(len(r.rstrip()) <= 79 for r in rows[3:21]), screen   # text rows stay within columns 1-78
        mame.press("Break")
        check(mame, "ENTER: read")
        mame.press("Break")
        check(mame, "MAIN MENU")

        print("network status")
        mame.type("7")
        check(mame, "NETWORK STATUS")
        mame.type("t")
        check(mame, "accepted")
        screen = mame.screen()
        assert "GET /api/ping ... OK" in screen, screen
        mame.type(" ")
        time.sleep(1)
        mame.press("Break")
        check(mame, "MAIN MENU")

        print("quit and start again: settings come back from the FujiNet")
        mame.type("q")
        check(mame, "LS-DOS Ready")
        mame.type("FUJIBLOG\n")
        check(mame, "MAIN MENU")
        check(mame, base)
        mame.type("1")
        check(mame, "* Hello from a Model 4P")
        print("SMOKE OK")
        return 0
    except (TimeoutError, AssertionError) as e:
        print("SMOKE FAILED:", e)
        print("logs in", tmp)
        tmp = None
        return 1
    finally:
        if mame:
            mame.stop()
        for p in procs:
            p.terminate()
        if tmp:
            shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
