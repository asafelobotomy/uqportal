#!/usr/bin/env python3
"""An app asking xdg-desktop-portal (org.freedesktop.portal.*), the way Firefox, an Electron app
or a Flatpak does. A request stays on the bus until its Request's Response signal arrives.

    portal-client.py file TITLE FOLDER   FileChooser.OpenFile: prints the response and the URIs
    portal-client.py exports IFACE...    prints each org.freedesktop.portal.IFACE the frontend
                                         offers (it offers one only when a backend serves it)
    portal-client.py email TO SUBJECT    Email.ComposeEmail: prints the response
    portal-client.py account REASON      Account.GetUserInformation: prints the response, the id
                                         and the name
    portal-client.py launcher NAME ICON ID
                                         DynamicLauncher.PrepareInstall with the picture ICON, then
                                         Install as ID.desktop: prints the response and the name
    portal-client.py print FILE TITLE    Print.PreparePrint, then Print.Print of FILE with its
                                         token: prints both responses and the settings' printer
"""
import sys

from gi.repository import Gio, GLib

bus = Gio.bus_get_sync(Gio.BusType.SESSION)
DEST, PATH = "org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop"


def request(iface, method, signature, args, token="smoke", fds=None):
    """Calls IFACE.METHOD with ARGS, whose last one is the options dict (handle_token is added),
    and returns (response, results) from the Response signal. An 'h' argument indexes FDS."""
    sender = bus.get_unique_name()[1:].replace(".", "_")
    handle = f"{PATH}/request/{sender}/{token}"
    loop, got = GLib.MainLoop(), []

    def on_response(_bus, _sender, _path, _iface, _signal, params):
        got.append(params.unpack())
        loop.quit()

    bus.signal_subscribe(DEST, "org.freedesktop.portal.Request", "Response", handle, None,
                         Gio.DBusSignalFlags.NO_MATCH_RULE, on_response)
    args[-1]["handle_token"] = GLib.Variant("s", token)
    bus.call_with_unix_fd_list_sync(DEST, PATH, f"org.freedesktop.portal.{iface}", method,
                                    GLib.Variant(signature, tuple(args)), None, Gio.DBusCallFlags.NONE, -1, fds, None)
    GLib.timeout_add_seconds(60, loop.quit)
    loop.run()
    return got[0] if got else (None, {})


def exports(names):
    xml = bus.call_sync(DEST, PATH, "org.freedesktop.DBus.Introspectable", "Introspect", None,
                        GLib.VariantType("(s)"), Gio.DBusCallFlags.NONE, -1, None).unpack()[0]
    offered = {i.name for i in Gio.DBusNodeInfo.new_for_xml(xml).interfaces}
    for n in names:
        if f"org.freedesktop.portal.{n}" in offered:
            print(n)


mode, rest = sys.argv[1], sys.argv[2:]
if mode == "file":
    title, folder = rest
    code, results = request("FileChooser", "OpenFile", "(ssa{sv})",
                            ["", title, {"current_folder": GLib.Variant("ay", folder.encode() + b"\0")}])
    print(code, " ".join(results.get("uris", [])), flush=True)
elif mode == "exports":
    exports(rest)
elif mode == "email":
    to, subject = rest
    code, _ = request("Email", "ComposeEmail", "(sa{sv})",
                      ["", {"address": GLib.Variant("s", to), "subject": GLib.Variant("s", subject)}])
    print(code, flush=True)
elif mode == "account":
    code, results = request("Account", "GetUserInformation", "(sa{sv})",
                            ["", {"reason": GLib.Variant("s", rest[0])}])
    print(code, results.get("id", ""), results.get("name", ""), flush=True)
elif mode == "launcher":
    name, icon, desktop_id = rest
    with open(icon, "rb") as f:
        icon_v = GLib.Variant("(sv)", ("bytes", GLib.Variant("ay", f.read())))
    code, results = request("DynamicLauncher", "PrepareInstall", "(ssva{sv})", ["", name, icon_v, {}])
    if code == 0:
        entry = f"[Desktop Entry]\nType=Application\nName={results['name']}\nExec=true\n"
        bus.call_sync(DEST, PATH, "org.freedesktop.portal.DynamicLauncher", "Install",
                      GLib.Variant("(sssa{sv})", (results["token"], f"{desktop_id}.desktop", entry, {})),
                      None, Gio.DBusCallFlags.NONE, -1, None)
    print(code, results.get("name", ""), flush=True)
elif mode == "print":
    path, title = rest
    code, results = request("Print", "PreparePrint", "(ssa{sv}a{sv}a{sv})", ["", title, {}, {}, {}], "prepare")
    settings = results.get("settings", {})
    printed = None
    if code == 0:
        fds = Gio.UnixFDList()
        with open(path, "rb") as f:
            handle = fds.append(f.fileno())
        printed, _ = request("Print", "Print", "(ssha{sv})",
                             ["", title, handle, {"token": GLib.Variant("u", results["token"])}], "print", fds)
    print(code, printed, settings.get("printer", ""), flush=True)
else:
    sys.exit(f"portal-client.py: unknown mode {mode}")
