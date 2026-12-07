#!/usr/bin/env python3
"""Probe actual legacy apps on an isolated X11/AT-SPI bus.

An absent editable accessible is a reported compatibility limitation, not
an automatic-show pass. Keep the manual OSK contract mandatory.
"""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

import gi
gi.require_version("Atspi", "2.0")
from gi.repository import Atspi


def run(*args):
    return subprocess.check_output(args, text=True, timeout=5)


def wait_for(fn, message):
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        result = fn()
        if result:
            return result
        time.sleep(.05)
    raise AssertionError(message)


def visible_window(pattern):
    try:
        return run("xdotool", "search", "--onlyvisible", "--class", pattern).splitlines()[-1]
    except (subprocess.CalledProcessError, IndexError):
        return None


def accessible_focus(pid):
    desktop = Atspi.get_desktop(0)
    apps = [desktop.get_child_at_index(i) for i in range(desktop.get_child_count())]
    app = next((a for a in apps if a and a.get_process_id() == pid), None)
    if app is None:
        return "no-application"
    todo = [app]
    for _ in range(128):
        if not todo:
            break
        obj = todo.pop()
        states = obj.get_state_set()
        if states.contains(Atspi.StateType.FOCUSED) and (
                states.contains(Atspi.StateType.EDITABLE) or
                obj.get_role() in (Atspi.Role.TERMINAL, Atspi.Role.PASSWORD_TEXT)):
            return "editable-focus"
        todo.extend(child for i in range(min(32, obj.get_child_count()))
                    if (child := obj.get_child_at_index(i)) is not None)
    return "no-editable-focus"


def test(daemon):
    Atspi.init()
    with tempfile.TemporaryDirectory(prefix="pb626-legacy-osk-") as tmp:
        root = Path(tmp)
        (root / "fixture.txt").write_text("Legacy editor fixture\n")
        (root / "fixture.html").write_text(
            "<html><title>PB626 legacy browser fixture</title>"
            "<body><input type=text value=fixture></body></html>")
        env = dict(os.environ, HOME=tmp, XDG_CONFIG_HOME=tmp)
        wm = subprocess.Popen(["openbox"], env=env)
        keyboard = subprocess.Popen([daemon], env=env)
        try:
            def keyboard_id():
                match = re.search(r'(0x[0-9a-f]+) "Kaarne Keyboard"',
                                  run("xwininfo", "-root", "-tree"))
                return match.group(1) if match else None
            kid = wait_for(keyboard_id, "OSK not started")

            def shown():
                return "Map State: IsViewable" in run("xwininfo", "-id", kid)

            for name, args, pattern in (
                ("NEdit", ["nedit", "-geometry", "560x360+10+10", str(root / "fixture.txt")], "nedit"),
                ("Dillo", ["dillo", "-g", "560x360+10+10", (root / "fixture.html").as_uri()], "dillo"),
            ):
                app = subprocess.Popen(args, env=env)
                try:
                    wid = wait_for(lambda: visible_window(pattern), f"{name} not mapped")
                    run("xdotool", "windowfocus", "--sync", wid)
                    if name == "NEdit":
                        run("xdotool", "mousemove", "--window", wid, "110", "150", "click", "1")
                    else:
                        run("xdotool", "key", "ctrl+l")
                    time.sleep(.6)
                    state = accessible_focus(app.pid)
                    auto = shown()
                    print(f"{name}: AT-SPI={state} automatic-visible={int(auto)}", flush=True)
                    if state == "editable-focus":
                        assert auto, f"{name}: focused editable accessible did not open OSK"
                    # A known unsupported client still needs a working manual
                    # command. Do not assert auto-show merely from its class.
                    if auto:
                        run(daemon, "--toggle")
                        wait_for(lambda: not shown(), f"{name}: automatic OSK did not close")
                    run(daemon, "--toggle")
                    wait_for(shown, f"{name}: manual OSK did not open")
                    time.sleep(.3)
                    assert shown(), f"{name}: manual OSK dismissed"
                    run(daemon, "--toggle")
                    wait_for(lambda: not shown(), f"{name}: manual OSK did not close")
                finally:
                    app.terminate()
                    app.wait(timeout=5)
        finally:
            for proc in (keyboard, wm):
                proc.terminate()
                proc.wait(timeout=5)


if __name__ == "__main__":
    test(sys.argv[1])
