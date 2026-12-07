#!/usr/bin/env python3
"""Require actual accessible focus and automatic OSK in real desktop apps."""
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import time

import gi
gi.require_version("Atspi", "2.0")
from gi.repository import Atspi, GLib


def run(*args):
    return subprocess.check_output(args, text=True, timeout=5)


def wait_for(fn, message):
    deadline = time.monotonic() + 10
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
    try:
        desktop = Atspi.get_desktop(0)
        for i in range(desktop.get_child_count()):
            app = desktop.get_child_at_index(i)
            if not app or app.get_process_id() != pid:
                continue
            todo = [app]
            for _ in range(256):
                if not todo:
                    break
                obj = todo.pop()
                states = obj.get_state_set()
                if states.contains(Atspi.StateType.FOCUSED) and (
                        states.contains(Atspi.StateType.EDITABLE) or
                        obj.get_role() == Atspi.Role.TERMINAL):
                    return obj
                todo.extend(child for j in range(min(64, obj.get_child_count()))
                            if (child := obj.get_child_at_index(j)) is not None)
    except GLib.Error:
        # A disappearing accessible during startup is not a passing result.
        pass
    return None


def keyboard_id():
    match = re.search(r'(0x[0-9a-f]+) "Kaarne Keyboard"',
                      run("xwininfo", "-root", "-tree"))
    return match.group(1) if match else None


def stop(proc):
    if proc.poll() is None:
        proc.terminate()
        proc.wait(timeout=5)


def test(daemon, wm_binary, names):
    Atspi.init()
    with tempfile.TemporaryDirectory(prefix="pb626-app-osk-") as tmp:
        fixture = Path(tmp)/"fixture.txt"
        fixture.write_text("Accessible editor fixture\n")
        env = dict(os.environ, HOME=tmp, XDG_CONFIG_HOME=tmp,
                   GNOME_ACCESSIBILITY="1", GTK_A11Y="1")
        env.pop("NO_AT_BRIDGE", None)
        apps = {
            "mousepad": ["mousepad", "--disable-server", str(fixture)],
            "lxterminal": ["lxterminal", "--no-remote"],
        }
        wm = subprocess.Popen([wm_binary], env=env)
        try:
            for name in names:
                keyboard = subprocess.Popen([daemon], env=env)
                app = None
                try:
                    kid = wait_for(keyboard_id, "OSK not started")
                    time.sleep(.4)

                    def shown():
                        return "Map State: IsViewable" in run("xwininfo", "-id", kid)

                    assert not shown(), "OSK unexpectedly visible before application"
                    app = subprocess.Popen(apps[name], env=env)
                    wid = wait_for(lambda: visible_window(name), f"{name} not mapped")
                    run("xdotool", "windowfocus", "--sync", wid)
                    if name == "mousepad":
                        run("xdotool", "mousemove", "--window", wid, "100", "120", "click", "1")
                    # No mouse click for LXTerminal: a class-based pointer
                    # fallback must not be able to satisfy this assertion.
                    focus = wait_for(lambda: accessible_focus(app.pid),
                                     f"{name}: no focused editable AT-SPI object")
                    if name == "lxterminal":
                        assert focus.get_role() == Atspi.Role.TERMINAL
                    wait_for(shown, f"{name}: semantic focus did not open OSK")
                    run(daemon, "--toggle")
                    wait_for(lambda: not shown(), f"{name}: explicit hide failed")
                    run(daemon, "--toggle")
                    wait_for(shown, f"{name}: manual open failed")
                    time.sleep(.3)
                    assert shown(), f"{name}: manual OSK dismissed"
                    run(daemon, "--toggle")
                    wait_for(lambda: not shown(), f"{name}: manual close failed")
                    print(f"{name}: editable AT-SPI focus, automatic and manual OSK: OK", flush=True)
                finally:
                    if app is not None:
                        stop(app)
                    stop(keyboard)
        finally:
            stop(wm)


if __name__ == "__main__":
    test(sys.argv[1], sys.argv[2], sys.argv[3:])
