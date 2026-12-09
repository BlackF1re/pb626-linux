#!/usr/bin/env python3
"""Example external Kaarne widget. Run in the desktop D-Bus session."""
from gi.repository import Gio, GLib

BUS = "org.kaarne.PanelWidgets1"
PATH = "/org/kaarne/PanelWidgets1"
SERVICE = "org.example.KaarneClock"
loop = GLib.MainLoop()

def publish(conn):
    value = GLib.DateTime.new_now_local().format("%H:%M")
    conn.call(BUS, PATH, BUS, "Publish",
              GLib.Variant("(sssssib)", (SERVICE, "clock", "Clock", value,
                                         "External widget", -1, True)),
              None, Gio.DBusCallFlags.NO_AUTO_START, 1500, None, None)
    return True

def acquired(conn, name):
    conn.signal_subscribe(None, BUS, "Activated", PATH, None,
                          Gio.DBusSignalFlags.NONE,
                          lambda *_: print("Widget tapped", flush=True))
    publish(conn)
    GLib.timeout_add_seconds(60, publish, conn)

owner = Gio.bus_own_name(Gio.BusType.SESSION, SERVICE, Gio.BusNameOwnerFlags.NONE,
                         None, acquired, lambda *_: loop.quit())
try:
    loop.run()
finally:
    Gio.bus_unown_name(owner)
