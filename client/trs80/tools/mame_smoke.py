"""mame_smoke.py -- boots build/FUJIBLOG.CMD on MAME's Model 4P and drives it end to end:
  local FujiBlogger server (../../server, uv) with a test API key and two seeded posts
  <- the fujinet-nio POSIX build (fujibus-rs232) on MAME's serial pty
  <- FUJIBLOG/CMD under LS-DOS 6.3.1.

Checks: configuration (URL and key typed in, saved to the FujiNet app store), the post list,
Network Status (ping and key), quit, and that a second start reads the saved settings back.

Needs mame, z88dk, uv and the boot-trs80-4p checkout with its LS-DOS image and 4P ROMs
(BOOT_4P, default ~/dev/fujinet-nio-workspace/external/boot-trs80-4p) and a built
fujinet-nio (NIO_BIN, default .../repos/fujinet-nio/build/fujibus-rs232-debug/fujinet-nio).
Set MAME4P_WINDOW=1 to watch. Exits non-zero on the first failed check."""
import json, os, secrets, shutil, socket, subprocess, sys, tempfile, time, urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
TRS80 = os.path.dirname(HERE)
SERVER = os.path.join(TRS80, "..", "..", "server")
WS = os.path.expanduser(os.environ.get("NIO_WORKSPACE", "~/dev/fujinet-nio-workspace"))
BOOT = os.environ.get("BOOT_4P", os.path.join(WS, "external", "boot-trs80-4p"))
NIO = os.environ.get("NIO_BIN", os.path.join(WS, "repos", "fujinet-nio", "build", "fujibus-rs232-debug", "fujinet-nio"))
KEY = "4p-smoke-key"

sys.path.insert(0, BOOT)
from tests.test_mame_config import TEST_DROP  # noqa: E402
from tests.test_mame_integration import BASE, ROMS  # noqa: E402
from tools.make_boot_image import make_boot_image  # noqa: E402
from tools.mame4p import Mame4P  # noqa: E402
from trs80 import dmk, lsdosfs  # noqa: E402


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


def put_post(base, title, published):
    body = json.dumps({"title": title, "markdown_body": "# hi", "category": "retro", "published": published}).encode()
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
        put_post(base, "Hello from a Model 4P", True)
        put_post(base, "A draft", False)

        with open(os.path.join(TRS80, "build", "FUJIBLOG.CMD"), "rb") as f:
            cmd = f.read()
        disk = os.path.join(tmp, "boot.dmk")
        make_boot_image(BASE, disk, drop=TEST_DROP)
        with open(disk, "rb") as f:
            img = dmk.parse_dmk(f.read())
        img = lsdosfs.add_file(img, "FUJIBLOG/CMD", cmd)
        with open(disk, "wb") as f:
            f.write(img.to_bytes())

        mame = Mame4P(ROMS, disk)
        mame.start()
        mame.wait_for("Date MM/DD/YY", 120)
        mame.type("01/02/26\n")
        mame.wait_for("Time HH:MM:SS", 30)
        mame.type("\n")
        mame.wait_for("LS-DOS Ready", 30)
        run = os.path.join(tmp, "nio")
        os.makedirs(run)
        procs.append(subprocess.Popen([NIO], cwd=run, env=dict(os.environ, FN_SERIAL_PORT=mame.pty),
                                      stdout=open(os.path.join(tmp, "nio.log"), "w"), stderr=subprocess.STDOUT))
        time.sleep(3)

        print("first start")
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
