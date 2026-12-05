"""Exercise both PB626 app-list bindings through Kaarne and Matchbox."""

import ctypes as c
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time


class ClientMessage(c.Structure):
    _fields_ = [
        ("type", c.c_int), ("serial", c.c_ulong), ("send_event", c.c_int),
        ("display", c.c_void_p), ("window", c.c_ulong), ("message_type", c.c_ulong),
        ("format", c.c_int), ("data", c.c_long * 5),
    ]


class Event(c.Union):
    _fields_ = [("message", ClientMessage), ("padding", c.c_long * 24)]


def wait_for(check, label):
    deadline = time.monotonic() + 12
    while time.monotonic() < deadline:
        try:
            result = check()
            if result:
                return result
        except (subprocess.CalledProcessError, ValueError):
            pass
        time.sleep(0.08)
    raise AssertionError(label)


def output(*args):
    return subprocess.check_output(args, text=True, stderr=subprocess.DEVNULL, timeout=5).strip()


def stop(process):
    if process is not None and process.poll() is None:
        process.terminate()
        try:
            process.wait(timeout=5)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()


def check(manager_path, bindings):
    lib = c.CDLL("libX11.so.6")
    pointer, xid = c.c_void_p, c.c_ulong
    lib.XOpenDisplay.argtypes, lib.XOpenDisplay.restype = [c.c_char_p], pointer
    lib.XDefaultRootWindow.argtypes, lib.XDefaultRootWindow.restype = [pointer], xid
    lib.XInternAtom.argtypes, lib.XInternAtom.restype = [pointer, c.c_char_p, c.c_int], xid
    lib.XSendEvent.argtypes = [pointer, xid, c.c_int, c.c_long, c.POINTER(Event)]
    lib.XSync.argtypes = [pointer, c.c_int]
    lib.XCreateSimpleWindow.argtypes = [
        pointer, xid, c.c_int, c.c_int, c.c_uint, c.c_uint, c.c_uint, xid, xid,
    ]
    lib.XCreateSimpleWindow.restype = xid
    lib.XStoreName.argtypes = [pointer, xid, c.c_char_p]
    lib.XMapWindow.argtypes = [pointer, xid]
    lib.XDestroyWindow.argtypes = [pointer, xid]
    lib.XCloseDisplay.argtypes = [pointer]
    display = lib.XOpenDisplay(None)
    assert display
    root = lib.XDefaultRootWindow(display)
    atom = lib.XInternAtom(display, b"_LINUX_DESKTOP_BUTTON", 0)
    wm = shell = None

    def edge(key, value):
        event = Event()
        event.message = ClientMessage(33, 0, 1, display, root, atom, 32, (c.c_long * 5)(key, value))
        assert lib.XSendEvent(display, root, 0, 1 << 17, c.byref(event))
        lib.XSync(display, 0)

    def menu_tap():
        edge(3, 1)
        edge(3, 0)

    def home_hold():
        edge(2, 1)
        time.sleep(0.65)
        edge(2, 0)

    def focus(window, label):
        wait_for(lambda: int(output("xdotool", "getactivewindow")) == window, label)

    try:
        wm = subprocess.Popen([manager_path, "-use_titlebar", "no"])
        wait_for(lambda: "(WINDOW)" in output("xprop", "-root", "_NET_SUPPORTING_WM_CHECK"), "Matchbox ready")
        with tempfile.TemporaryDirectory() as temp:
            home = Path(temp)
            config = home / "config/kaarne"
            config.mkdir(parents=True)
            shutil.copyfile(bindings, config / "button-bindings.conf")
            (config / "desktop.conf").write_text("version=1\n")
            env = dict(os.environ, HOME=temp, LC_ALL="C.UTF-8",
                       XDG_CONFIG_HOME=str(home / "config"), XDG_DATA_HOME=str(home / "data"),
                       KAARNE_PHYSICAL_BUTTONS="1", KAARNE_EXTERNAL_IDLE="1")
            shell = subprocess.Popen(["kaarne"], env=env)
            desktop = wait_for(
                lambda: int(output("xdotool", "search", "--onlyvisible", "--name", "^Kaarne$").splitlines()[0]),
                "Kaarne ready",
            )
            focus(desktop, "Kaarne active at startup")

            app = lib.XCreateSimpleWindow(display, root, 0, 0, 240, 240, 0, 0, 0)
            lib.XStoreName(display, app, b"PB626 Menu test application")
            lib.XMapWindow(display, app)
            lib.XSync(display, 0)
            focus(app, "Test application active")
            for label, button in (("Menu tap", menu_tap), ("Home hold", home_hold)):
                for cycle in range(2):
                    button()
                    focus(desktop, f"{label} opens its list on cycle {cycle + 1}")
                    button()
                    focus(app, f"{label} closes its list on cycle {cycle + 1}")

            menu_tap()
            focus(desktop, "Menu opens catalog")
            home_hold()
            home_hold()
            focus(app, "Closing open windows after switching lists restores the application")

            home_hold()
            focus(desktop, "Home hold opens window list before the application closes")
            lib.XDestroyWindow(display, app)
            lib.XSync(display, 0)
            wait_for(lambda: f"{app:#x}" not in output("xprop", "-root", "_NET_CLIENT_LIST"),
                     "Closed application removed from Matchbox")
            home_hold()
            focus(desktop, "Closing the list falls back to Kaarne after application closes")
            assert shell.poll() is None
    finally:
        stop(shell)
        stop(wm)
        lib.XCloseDisplay(display)


if __name__ == "__main__":
    check(*sys.argv[1:])
