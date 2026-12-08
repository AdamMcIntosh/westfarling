#!/usr/bin/python3
# Scoped org.freedesktop.ScreenSaver inhibitor for Westfarthing's bar widget.
# Started only while Owl is active; closes cleanly when stdin closes or SIGTERM arrives.

import json
import os
import signal
import sys

import gi

gi.require_version("Gio", "2.0")
gi.require_version("GLibUnix", "2.0")
from gi.repository import Gio, GLib, GLibUnix  # noqa: E402

SERVICE = "org.freedesktop.ScreenSaver"
OBJECT_PATH = "/org/freedesktop/ScreenSaver"
INTERFACE = "org.freedesktop.ScreenSaver"


def emit(payload):
    try:
        print(json.dumps(payload), flush=True)
    except BrokenPipeError:
        pass


def main():
    try:
        bus = Gio.bus_get_sync(Gio.BusType.SESSION, None)
    except GLib.Error as err:
        emit({"status": "error", "message": str(err)[:160]})
        return 1

    try:
        reply = bus.call_sync(
            SERVICE,
            OBJECT_PATH,
            INTERFACE,
            "Inhibit",
            GLib.Variant("(ss)", ("Westfarthing", "Owl bar session")),
            GLib.VariantType("(u)"),
            Gio.DBusCallFlags.NONE,
            5000,
            None,
        )
        (cookie,) = reply.unpack()
    except GLib.Error as err:
        emit({"status": "error", "message": str(err)[:160]})
        return 1

    loop = GLib.MainLoop()
    state = {"cookie": cookie, "restarted": False}

    def release():
        c = state["cookie"]
        if c is not None:
            state["cookie"] = None
            try:
                bus.call_sync(
                    SERVICE,
                    OBJECT_PATH,
                    INTERFACE,
                    "UnInhibit",
                    GLib.Variant("(u)", (c,)),
                    None,
                    Gio.DBusCallFlags.NONE,
                    1500,
                    None,
                )
            except GLib.Error:
                pass

    def on_owner_changed(_conn, _sender, _path, _iface, _sig, params):
        name, old_owner, _new_owner = params.unpack()
        if name == SERVICE and old_owner:
            state["cookie"] = None
            state["restarted"] = True
            emit({"status": "restarted"})
            loop.quit()

    bus.signal_subscribe(
        "org.freedesktop.DBus",
        "org.freedesktop.DBus",
        "NameOwnerChanged",
        "/org/freedesktop/DBus",
        SERVICE,
        Gio.DBusSignalFlags.NONE,
        on_owner_changed,
    )

    def on_stdin(fd, condition):
        if condition & GLib.IOCondition.IN and not (
            condition & (GLib.IOCondition.HUP | GLib.IOCondition.ERR)
        ):
            if os.read(fd, 4096):
                return GLib.SOURCE_CONTINUE
        loop.quit()
        return GLib.SOURCE_REMOVE

    GLibUnix.fd_add_full(
        GLib.PRIORITY_DEFAULT,
        sys.stdin.fileno(),
        GLib.IOCondition.IN | GLib.IOCondition.HUP | GLib.IOCondition.ERR,
        on_stdin,
    )
    GLibUnix.signal_add(
        GLib.PRIORITY_DEFAULT,
        signal.SIGTERM,
        lambda: (loop.quit(), GLib.SOURCE_REMOVE)[1],
    )
    GLibUnix.signal_add(
        GLib.PRIORITY_DEFAULT,
        signal.SIGINT,
        lambda: (loop.quit(), GLib.SOURCE_REMOVE)[1],
    )

    emit({"status": "active"})
    loop.run()
    release()
    return 2 if state["restarted"] else 0


if __name__ == "__main__":
    sys.exit(main())
