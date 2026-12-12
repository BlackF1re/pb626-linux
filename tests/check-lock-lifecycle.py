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
               LC_ALL="C.UTF-8", XSECURELOCK_NO_COMPOSITE="1")
    for name in ("KAARNE_SESSION_LOCK", "KAARNE_LOCK_ON_START"):
        env.pop(name, None)
    refresh = root / "refresh"
    shim = root / "bin"
    shim.mkdir()
    executable = shim / "kaarne"
    executable.write_text(
        '#!/bin/sh\n'
        'if [ "$1" = --full-refresh ]; then printf "refresh\\n" >>"$LOCK_TEST_REFRESH"; fi\n'
        'exec /usr/bin/kaarne "$@"\n'
    )
    executable.chmod(0o755)
    env.update(PATH=f"{shim}:{env['PATH']}", LOCK_TEST_REFRESH=str(refresh))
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

    def click(x, y, hold="0.20"):
        run("xdotool", "mousemove", str(x), str(y), "mousedown", "1", "sleep", hold,
            "mouseup", "1", "sleep", "0.16")

    def click_setting(row, x=380):
        # The portrait test layout uses a 96 px header and 68 px rows.
        click(x, 96 + row * 68 + 20)

    def pin(digits="1234"):
        run("xdotool", "key", "--delay", "55", *digits)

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

        setup = start("kaarne-lock-settings")
        settings_window = ready("Kaarne Lock Settings")
        try:
            run("xdotool", "mousemove", "--window", settings_window, "64", "48",
                "mousedown", "1", "sleep", "0.30")
            assert setup.poll() is None and window("Kaarne Lock Settings"), \
                "Back destroyed the settings window before the pointer was released"
            run("xdotool", "mousemove", "--window", settings_window, "64", "84")
        finally:
            run("xdotool", "mouseup", "1")
        assert setup.wait(timeout=5) == 1, "Back did not exit within the shared header target"

        setup = start("kaarne-lock-settings")
        run("xdotool", "windowfocus", ready("Kaarne Lock Settings"))
        click_setting(6, 500)
        pin()
        time.sleep(0.55)
        pin()
        assert setup.wait(timeout=20) == 0
        assert credential.stat().st_mode & 0o777 == 0o600
        fields = credential.read_text().split()
        assert fields[8].startswith("$y$") and fields[-3:] == ["1", "1", "4"]
        credential.write_text(" ".join(["1", *fields[1:-3]]) + "\n")

        run("kaarne-session-event", "sleep")
        assert locker_pid.exists() and (state / "grabbed").exists() and (state / "painted").exists()
        assert not window("Kaarne Sleep"), "Sleep used an unauthenticated cover despite a PIN"
        snapshots = list(runtime.glob("kaarne-lock.*/filtered.pgm"))
        assert len(snapshots) == 1, "Secure sleep lost its filtered backdrop"
        snapshot = snapshots[0]
        assert snapshot.stat().st_mode & 0o777 == 0o600
        assert snapshot.parent.stat().st_mode & 0o777 == 0o700
        magic, size, maximum, pixels = snapshot.read_bytes().split(b"\n", 3)
        w, h = map(int, size.split())
        assert magic == b"P5" and maximum == b"255" and len(pixels) == w * h
        assert min(pixels) < 255, "Secure sleep snapshot is entirely white"
        pid = locker_pid.read_text()
        run("kaarne-lock", "--request-sleep")
        assert locker_pid.read_text() == pid, "Repeated lock replaced an active locker"
        run("kaarne-session-event", "wake", "--wait-frame")
        assert (state / "auth-ready").exists() and (state / "presenting").exists()
        ready("Kaarne Unlock")
        pin()
        run("xdotool", "key", "Return")
        time.sleep(0.5)
        assert locker_pid.exists(), "Input was accepted before the lock frame reached the panel"
        run("kaarne-session-event", "wake-presented")
        time.sleep(0.1)
        pin("1111")
        run("xdotool", "key", "Return")
        time.sleep(0.45)
        assert locker_pid.exists(), "Wrong PIN unlocked the session"
        assert not refresh.exists(), "A wrong PIN caused a full display refresh"
        time.sleep(2.3)
        for x, y in [(268, 280), (380, 280), (492, 280), (268, 392), (268, 616)]:
            click(x, y, hold="0.065")
        unlocked()

        assert credential.read_text().split()[-3:] == ["1", "1", "4"], "Legacy PIN length was not recorded"
        assert refresh.read_text().splitlines() == ["refresh"]
        manual = subprocess.run(("kaarne-session-event", "toggle"), env=env, timeout=20)
        assert manual.returncode == 2 and not locker_pid.exists()

        run("kaarne-session-event", "sleep")
        run("kaarne-session-event", "wake")
        ready("Kaarne Unlock")
        run("xdotool", "key", "1", "2", "3")
        run("kaarne-session-event", "sleep")
        wait_for(lambda: not window("Kaarne Unlock"), "Sleep left a partially entered PIN visible")
        run("kaarne-session-event", "wake")
        ready("Kaarne Unlock")
        pin("4")
        time.sleep(0.45)
        assert locker_pid.exists(), "A partially entered PIN survived sleep"
        pin("99")
        run("xdotool", "mousemove", "492", "616", "mousedown", "1", "sleep", "0.85",
            "mouseup", "1", "sleep", "0.16")
        click(268, 616)
        for x, y in [(268, 280), (380, 280), (492, 280), (268, 392)]:
            click(x, y)
        unlocked()

        setup = start("kaarne-lock-settings")
        run("xdotool", "windowfocus", ready("Kaarne Lock Settings"))
        click_setting(8)
        click_setting(0, 110)
        click_setting(5, 230)
        click_setting(5, 500)
        click_setting(5, 500)
        click_setting(6, 500)
        pin()
        time.sleep(0.55)
        correct = [(110, 260), (648, 260), (648, 836)]
        gesture(correct)
        time.sleep(0.55)
        gesture(correct)
        assert setup.wait(timeout=20) == 0
        assert credential.read_text().startswith("3 1 5 4 ")

        shell.terminate()
        shell.wait(timeout=10)
        autostart_dir = config.parent / "autostart"
        autostart_dir.mkdir()
        started = root / "desktop-started"
        (autostart_dir / "startup-check.desktop").write_text(
            f"[Desktop Entry]\nType=Application\nName=Startup check\nExec=/usr/bin/touch {started}\n")
        wm = shim / "test-wm"
        wm.write_text("#!/bin/sh\nexec /bin/sleep 600\n")
        wm.chmod(0o755)
        env["KAARNE_WM"] = str(wm)
        # Exercise the real Kaarne lifecycle against a disposable board
        # adapter. No USB hardware or system suspend is used in the fixture.
        policy_log = root / "usb-policy"
        policy = shim / "board-policy"
        policy.write_text(
            '#!/bin/sh\n'
            'case "$1" in\n'
            'discover) printf "version\\t1\\noperations\\tusb-lock usb-unlock lock-light light-undim suspend\\n";;\n'
            'suspend) printf "%s\\n" "$*" >>"$LOCK_POLICY_LOG"; '
            'test "$(grep -c "^suspend " "$LOCK_POLICY_LOG")" -gt 1;;\n'
            'usb-lock|usb-unlock|lock-light|light-undim) printf "%s\\n" "$*" >>"$LOCK_POLICY_LOG";;\n'
            '*) exit 1;;\nesac\n')
        policy.chmod(0o755)
        env.update(KAARNE_PLATFORM=str(policy), LOCK_POLICY_LOG=str(policy_log))
        (config / "lock-idle.conf").write_text("1 0 1\n")
        startup = start("kaarne-session")
        ready("Kaarne Unlock")
        wait_for(started.exists, "Desktop autostart waited for the credential")
        ready("Kaarne")
        assert locker_pid.exists(), "Desktop did not start behind the lock"
        assert policy_log.read_text().splitlines()[0] == "usb-lock"
        wait_for(lambda: "lock-light 0" in policy_log.read_text().splitlines(),
                 "Locked inactivity did not dim the frontlight")
        wait_for(lambda: policy_log.read_text().splitlines().count("suspend s2idle") >= 2,
                 "Failed locked idle suspend was not retried")
        assert locker_pid.exists(), "Idle suspend attempt removed the locker"
        assert "usb-unlock" not in policy_log.read_text().splitlines()
        gesture(correct[:2])
        time.sleep(0.45)
        assert locker_pid.exists(), "Wrong pattern unlocked the session"
        time.sleep(2.3)
        gesture(correct)
        unlocked()
        assert startup.poll() is None, "Unlock ended the desktop session"
        wait_for(lambda: "usb-unlock" in policy_log.read_text().splitlines(),
                 "Authenticated unlock did not restore the default USB mode")
        log = policy_log.read_text().splitlines()
        assert log.index("usb-lock") < log.index("light-undim") < log.index("usb-unlock")
        env.pop("KAARNE_PLATFORM", None)
        env.pop("LOCK_POLICY_LOG", None)
        (config / "lock-idle.conf").unlink()
        assert refresh.read_text().splitlines() == ["refresh", "refresh"]
        startup.terminate()
        assert startup.wait(timeout=10) == 1
        wait_for(lambda: not window("Kaarne"), "Desktop did not exit with the session")

        (config / "desktop.conf").write_text("version=1\nidle_blank_minutes=4\n")
        run("xdotool", "mousemove", "20", "20")
        idle = start(idle_shell)
        ready("Kaarne")
        ready("Kaarne Blank")
        assert not locker_pid.exists(), "Idle blanking started the secure locker"
        click(380, 512)
        wait_for(lambda: not window("Kaarne Blank"), "Idle blank did not close after touch")
        idle.terminate()
        idle.wait(timeout=10)
        start("kaarne")
        ready("Kaarne")

        setup = start("kaarne-lock-settings")
        run("xdotool", "windowfocus", ready("Kaarne Lock Settings"))
        click_setting(7)
        gesture(correct[:2])
        time.sleep(0.45)
        assert credential.read_text().split()[-3:-1] == ["1", "0"], "Wrong pattern disabled locking"
        time.sleep(2.3)
        gesture(correct)
        wait_for(lambda: credential.read_text().split()[-3:-1] == ["0", "0"],
                 "Correct pattern did not disable locking")
        run("xdotool", "key", "Escape")
        setup.wait(timeout=10)
        run("kaarne-session-event", "startup")
        run("kaarne-session-event", "sleep")
        ready("Kaarne Sleep")
        assert not locker_pid.exists(), "Disabled locking took a secure lock"
        run("kaarne-session-event", "wake")
        wait_for(lambda: not window("Kaarne Sleep"), "Plain sleep cover did not close")

        setup = start("kaarne-lock-settings")
        run("xdotool", "windowfocus", ready("Kaarne Lock Settings"))
        click_setting(7)
        wait_for(lambda: credential.read_text().split()[-3:-1] == ["1", "0"],
                 "Re-enabling did not restore automatic locking")
        run("xdotool", "key", "Escape")
        setup.wait(timeout=10)
        run("kaarne-session-event", "sleep")
        run("kaarne-session-event", "wake")
        ready("Kaarne Unlock")
        gesture(correct)
        unlocked()
        assert refresh.read_text().splitlines() == ["refresh", "refresh"]
        for length in (6, 8):
            code = "12345678"[:length]
            setup = start("kaarne-lock-settings")
            run("xdotool", "windowfocus", ready("Kaarne Lock Settings"))
            if length == 6:
                click_setting(0, 110)
            click_setting(5)
            click_setting(6, 500)
            if length == 6:
                gesture(correct)
            else:
                pin("123456")
            time.sleep(0.55)
            pin(code[:-1])
            run("xdotool", "key", "Return")
            assert setup.poll() is None
            assert credential.read_text().split()[-1] != str(length)
            pin(code[-1])
            time.sleep(0.55)
            pin(code)
            assert setup.wait(timeout=20) == 0
            assert credential.read_text().split()[-1] == str(length)

            run("kaarne-session-event", "sleep")
            run("kaarne-session-event", "wake")
            ready("Kaarne Unlock")
            pin(code[:-1])
            run("xdotool", "key", "Return")
            time.sleep(0.45)
            assert locker_pid.exists(), f"PIN accepted fewer than {length} digits"
            pin(code[-1])
            unlocked()
        print("PIN and pattern enrollment, startup, wake, idle blanking and lock settings: OK")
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
