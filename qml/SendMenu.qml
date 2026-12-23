import QtQml.Models
import QtQuick
import UqPortal

// "Send to" in the file menu: the files picked go to the mail app as attachments, or to another
// of your devices over Tailscale (Taildrop). The devices are asked for when the right-click
// menu opens (fill), so the list is there by the time this submenu is.
UqMenu {
    id: sub
    required property var acts
    /// Files only: a folder can't be attached or dropped.
    property var paths: []
    /// What the delegate in UqMenu looks at: empty hides the submenu's entry.
    property var entries: []
    readonly property var sender: App.sender
    title: "Send to"

    function fill(rows, here) {
        const files = here && rows.length > 0 && rows.every(r => !r.isDir) ? rows.map(r => r.path) : [];
        paths = files;
        entries = files.length > 0 && acts.shows("send") ? [1] : [];
        if (entries.length > 0)
            sender.look();
    }

    UqMenuItem {
        text: "Email…"
        enabled: sub.sender.canEmail
        onTriggered: {
            if (!sub.sender.email(sub.paths))
                sub.acts.report("The mail app couldn't be started. Choose one in uQ Settings › Default apps.");
        }
    }
    UqMenuItem {
        text: "No other device of yours is on Tailscale"
        visible: sub.sender.devices.length === 0
        height: visible ? implicitHeight : 0
        enabled: false
    }
    Instantiator {
        model: sub.sender.devices
        delegate: UqMenuItem {
            required property var modelData
            text: modelData.name
            keys: "Taildrop"
            onTriggered: {
                sub.acts.pane.noted("Sending to “" + modelData.name + "”…");
                sub.sender.taildrop(sub.paths, modelData.host, modelData.name);
            }
        }
        onObjectAdded: (index, item) => sub.insertItem(index + 2, item)
        onObjectRemoved: (index, item) => sub.removeItem(item)
    }
    Connections {
        target: sub.sender
        function onSent(text) { sub.acts.pane.noted(text); }
        function onFailed(text) { sub.acts.report(text); }
    }
}
