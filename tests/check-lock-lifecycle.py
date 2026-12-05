"""Check the installed PIN and pattern lock across PB626 session transitions."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time


def wait_for(check, description, timeout=15):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        if check():
            return
        time.sleep(0.1)
    raise AssertionError(description)


def exercise(root, idle_shell):
    runtime = root / "run"
    runtime.mkdir(mode=0o700)
    config = root / "config/kaarne"
    config.mkdir(parents=True)
    credential = config / "lock.conf"
    env = dict(os.environ, XDG_CONFIG_HOME=str(config.parent), XDG_RUNTIME_DIR=str(runtime),
               LC_ALL="C.UTF-8", KAARNE_LOCK_BACKGROUND="white", XSECURELOCK_NO_COMPOSITE="1")
    for name in ("KAARNE_SESSION_LOCK", "KAARNE_LOCK_ON_START"):
        env.pop(name, None)
    display = env["DISPLAY"]
    state = runtime / ("kaarne-lock-" + display.replace(":", "_"))
    locker_pid = state / "pid"
    children = []

    def start(*cmd):
        child = subprocess.Popen(cmd, env=env)
        children.append(child)
        return child

    def run(*cmd):
        subprocess.run(cmd, env=env, check=True, timeout=20)

    def window(name):
        return subprocess.run(("xdotool", "search", "--onlyvisible", "--name", f"^{name}$"),
                              env=env, capture_output=True, text=True, timeout=5).stdout.split()

    def ready(name):
        wait_for(lambda: window(name), f"{name} never appeared")
        time.sleep(0.65)
        return window(name)[0]

    def click(x, y):
        run("xdotool", "mousemove", str(x), str(y), "mousedown", "1", "sleep", "0.20",
            "mouseup", "1", "sleep", "0.16")

    def pin(digits="123456"):
        run("xdotool", "key", "--delay", "55", *digits, "Return")

    def gesture(points):
        commands = ["mousemove", str(points[0][0]), str(points[0][1]), "mousedown", "1", "sleep", "0.22"]
        for x, y in points[1:]:
            commands.extend(("mousemove", str(x), str(y), "sleep", "0.22"))
        run("xdotool", *commands, "mouseup", "1")

    def unlocked():
        wait_for(lambda: not locker_pid.exists() and not window("Kaarne Unlock"),
                 "Correct credential did not unlock the session")

    try:
        shell = start("kaarne")
        ready("Kaarne")
        run("kaarne-session-event", "startup")
        run("kaarne-session-event", "sleep")
        ready("Kaarne Sleep")
        assert not locker_pid.exists(), "An unconfigured session took a secure lock"
        run("kaarne-session-event", "wake")
        wait_for(lambda: not window("Kaarne Sleep"), "Plain sleep cover did not close")
        credential.touch(mode=0o600)
        failed = subprocess.run(("kaarne-session-event", "sleep"), env=env, timeout=20)
        assert failed.returncode != 0 and not window("Kaarne Sleep"), "Invalid credentials failed open"
        credential.unlink()

        setup = start("kaarne-session-event", "toggle")
        run("xdotool", "windowfocus", ready("Kaarne Lock Settings"))
        click(500, 492)
        pin()
        time.sleep(0.55)
        pin()
        assert setup.wait(timeout=20) == 0
        assert credential.stat().st_mode & 0o777 == 0o600
        assert "123456" not in credential.read_text()

        run("kaarne-session-event", "sleep")
        assert locker_pid.exists() and (state / "grabbed").exists() and (state / "painted").exists()
        assert not window("Kaarne Sleep"), "Sleep used an unauthenticated cover despite a PIN"
        pid = locker_pid.read_text()
        run("kaarne-lock", "--request")
        assert locker_pid.read_text() == pid, "Repeated lock replaced an active locker"
        run("kaarne-session-event", "wake")
        ready("Kaarne Unlock")
        pin("111111")
        time.sleep(0.45)
        assert locker_pid.exists(), "Wrong PIN unlocked the session"
        time.sleep(2.3)
        for x, y in [(268, 280), (380, 280), (492, 280), (268, 392),
                     (380, 392), (492, 392), (492, 616)]:
            click(x, y)
        unlocked()

        run("kaarne-session-event", "toggle")
        ready("Kaarne Unlock")
        run("xdotool", "key", "1", "2", "3")
        run("kaarne-session-event", "sleep")
        wait_for(lambda: not window("Kaarne Unlock"), "Sleep left a partially entered PIN visible")
        run("kaarne-session-event", "wake")
        ready("Kaarne Unlock")
        pin("456")
        time.sleep(0.45)
        assert locker_pid.exists(), "A partially entered PIN survived sleep"
        time.sleep(2.3)
        pin()
        unlocked()

        setup = start("kaarne-lock-settings")
        run("xdotool", "windowfocus", ready("Kaarne Lock Settings"))
        pin()
        time.sleep(0.55)
        click(110, 90)
        click(230, 424)
        click(500, 424)
        click(500, 424)
        click(500, 492)
        correct = [(110, 260), (648, 260), (648, 836)]
        gesture(correct)
        time.sleep(0.55)
        gesture(correct)
        assert setup.wait(timeout=20) == 0
        assert credential.read_text().startswith("1 1 5 4 ")

        shell.terminate()
        shell.wait(timeout=10)
        startup = start("kaarne-session-event", "startup")
        ready("Kaarne Unlock")
        assert startup.poll() is None, "Startup continued before authentication"
        gesture(correct[:2])
        time.sleep(0.45)
        assert startup.poll() is None, "Wrong pattern unlocked the session"
        time.sleep(2.3)
        gesture(correct)
        assert startup.wait(timeout=20) == 0
        unlocked()

        (config / "desktop.conf").write_text("version=1\nidle_blank_minutes=4\n")
        run("xdotool", "mousemove", "20", "20")
        idle = start(idle_shell)
        ready("Kaarne")
        wait_for(locker_pid.exists, "Idle timer did not start the secure locker")
        run("kaarne-lock", "--wake")
        ready("Kaarne Unlock")
        gesture(correct)
        unlocked()
        idle.terminate()
        idle.wait(timeout=10)
        start("kaarne")
        ready("Kaarne")

        setup = start("kaarne-lock-settings")
        run("xdotool", "windowfocus", ready("Kaarne Lock Settings"))
        gesture(correct)
        time.sleep(0.55)
        click(380, 560)
        assert setup.wait(timeout=20) == 0
        assert not credential.exists(), "Lock could not be removed after authentication"
        run("kaarne-session-event", "startup")
        assert not locker_pid.exists()
        print("PIN and pattern enrollment, sleep, wake, manual lock, startup, idle and removal: OK")
    finally:
        if locker_pid.exists():
            try:
                os.kill(int(locker_pid.read_text()), 15)
            except (ValueError, ProcessLookupError, FileNotFoundError):
                pass
        for child in reversed(children):
            if child.poll() is None:
                child.terminate()
                try:
                    child.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    child.kill()
                    child.wait()


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="pb626-lock-test-") as directory:
        exercise(Path(directory), sys.argv[1])
