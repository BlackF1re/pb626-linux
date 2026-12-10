#!/usr/bin/env python3
"""Require actual accessible focus and automatic OSK in real desktop apps."""
import os
from pathlib import Path
import re
import shlex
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
        terminal_env = Path(tmp)/"terminal-env"
        # Exercise the same -e STRING and monochrome TERM contract as the
        # stock mc/htop/ncdu desktop entries, without depending on their UI.
        command = shlex.join(["env", "TERM=pb626-mono", "sh", "-c",
                             'printf "%s\\n" "$TERM" > "$1"; printf "PB626 accessible terminal\\n"; read line',
                             "sh", str(terminal_env)])
        apps = {
            "mousepad": ["mousepad", "--disable-server", str(fixture)],
            "lxterminal": ["lxterminal", "--no-remote", "-e", command],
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
                    # Require terminal focus without a pointer click.
                    focus = wait_for(lambda: accessible_focus(app.pid),
                                     f"{name}: no focused editable AT-SPI object")
                    if name == "lxterminal":
                        assert focus.get_role() == Atspi.Role.TERMINAL
                        wait_for(lambda: terminal_env.is_file() and
                                 terminal_env.read_text().strip() == "pb626-mono",
                                 "terminal command or monochrome TERM failed")
                        text = focus.get_text_iface()
                        assert text is not None, "terminal lacks accessible text"
                        wait_for(lambda: "PB626 accessible terminal" in
                                 (Atspi.Text.get_text(text, 0, Atspi.Text.get_character_count(text)) or ""),
                                 "terminal output is not accessible")
                    wait_for(shown, f"{name}: semantic focus did not open OSK")
                    run(daemon, "--toggle")
                    wait_for(lambda: not shown(), f"{name}: explicit hide failed")
                    if name == "lxterminal":
                        run("xdotool", "mousemove", "--window", wid, "100", "120", "click", "1")
                        wait_for(shown, "terminal semantic click did not reopen OSK")
                        run(daemon, "--toggle")
                        wait_for(lambda: not shown(), "terminal second dismissal failed")
                    run(daemon, "--toggle")
                    wait_for(shown, f"{name}: manual open failed")
                    time.sleep(.3)
                    assert shown(), f"{name}: manual OSK dismissed"
                    run(daemon, "--toggle")
                    wait_for(lambda: not shown(), f"{name}: manual close failed")
                    if name == "lxterminal":
                        # Inspect the real VTE selection interface independently of X11 PRIMARY.
                        # A missing AT-SPI range is evidence to retain the fallback, not a failed OSK.
                        selected = "PB626 accessible terminal"
                        focus = accessible_focus(app.pid)
                        assert focus is not None
                        iface = focus.get_text_iface()
                        content = Atspi.Text.get_text(iface, 0, Atspi.Text.get_character_count(iface)) or ""
                        start = content.index(selected)
                        try:
                            ok = Atspi.Text.add_selection(iface, start, start + len(selected))
                            count = Atspi.Text.get_n_selections(iface)
                            ranges = [Atspi.Text.get_selection(iface, i) for i in range(count)]
                            exact = any(Atspi.Text.get_text(iface, item.start_offset, item.end_offset) == selected
                                        for item in ranges)
                            assert ok and count == 1 and exact, "VTE accessible selection failed"
                            print(f"VTE semantic selection: add={ok}, count={count}, exact={exact}", flush=True)
                            resized = Atspi.Text.set_selection(iface, 0, start, start + 5) if exact else False
                            if resized:
                                region = Atspi.Text.get_selection(iface, 0)
                                resized = Atspi.Text.get_text(iface, region.start_offset, region.end_offset) == selected[:5]
                            assert resized, "VTE accessible resize failed"
                            print(f"VTE semantic selection resize: {resized}", flush=True)
                            for i in range(Atspi.Text.get_n_selections(iface) - 1, -1, -1):
                                Atspi.Text.remove_selection(iface, i)

                            # Native pointer selection is the production long-hold/drag path.
                            left = Atspi.Text.get_character_extents(iface, start, Atspi.CoordType.SCREEN)
                            right = Atspi.Text.get_character_extents(iface, start + len(selected) - 1,
                                                                     Atspi.CoordType.SCREEN)
                            assert left.width > 0 and right.width > 0 and left.y == right.y
                            run("xdotool", "mousemove", str(left.x + 1), str(left.y + left.height // 2),
                                "mousedown", "1", "sleep", ".1", "mousemove",
                                str(right.x + right.width - 1), str(right.y + right.height // 2),
                                "sleep", ".1", "mouseup", "1")
                            def native_range():
                                if Atspi.Text.get_n_selections(iface) != 1:
                                    return False
                                region = Atspi.Text.get_selection(iface, 0)
                                return selected in (Atspi.Text.get_text(iface, region.start_offset, region.end_offset) or "")
                            try:
                                wait_for(native_range, "native VTE selection has no matching accessible range")
                                print("VTE native pointer selection: exact accessible range OK", flush=True)
                            except AssertionError as exc:
                                raise AssertionError(f"VTE native pointer selection: {exc}") from exc
                        except (GLib.Error, AttributeError, TypeError, AssertionError) as exc:
                            raise AssertionError(f"VTE semantic selection unavailable: {exc}") from exc
                    print(f"{name}: editable AT-SPI focus, automatic and manual OSK: OK", flush=True)
                finally:
                    if app is not None:
                        stop(app)
                    stop(keyboard)
        finally:
            stop(wm)


if __name__ == "__main__":
    test(sys.argv[1], sys.argv[2], sys.argv[3:])
