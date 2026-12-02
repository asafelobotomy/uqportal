#!/usr/bin/env python3
"""An app asking xdg-desktop-portal for a file, the way Firefox or an Electron app does: calls
org.freedesktop.portal.FileChooser.OpenFile, stays on the bus until the Request's Response
signal arrives, and prints the response code and the URIs.

    portal-client.py TITLE FOLDER
"""
import sys

from gi.repository import Gio, GLib

title, folder = sys.argv[1], sys.argv[2]
bus = Gio.bus_get_sync(Gio.BusType.SESSION)
sender = bus.get_unique_name()[1:].replace(".", "_")
token = "smoke"
handle = f"/org/freedesktop/portal/desktop/request/{sender}/{token}"
loop = GLib.MainLoop()


def on_response(_bus, _sender, _path, _iface, _signal, params):
    code, results = params.unpack()
    print(code, " ".join(results.get("uris", [])), flush=True)
    loop.quit()


bus.signal_subscribe("org.freedesktop.portal.Desktop", "org.freedesktop.portal.Request", "Response",
                     handle, None, Gio.DBusSignalFlags.NO_MATCH_RULE, on_response)
options = {"handle_token": GLib.Variant("s", token),
           "current_folder": GLib.Variant("ay", folder.encode() + b"\0")}
bus.call_sync("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
              "org.freedesktop.portal.FileChooser", "OpenFile",
              GLib.Variant("(ssa{sv})", ("", title, options)), None, Gio.DBusCallFlags.NONE, -1, None)
GLib.timeout_add_seconds(60, loop.quit)
loop.run()
