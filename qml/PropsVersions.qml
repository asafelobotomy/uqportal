import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// Properties › Earlier versions: what a file or folder was, from the snapshots the computer
// already keeps (versions.h). Up and Down pick one, Enter opens it (a folder: looks inside).
// Copy out puts it beside today's under a name with its date; Put back swaps it in and sends
// today's to the trash, and Ctrl+Z takes that back.
ColumnLayout {
    id: page
    required property string path
    required property var acts
    /// Something was opened or started: the window is no longer needed.
    signal finished()

    readonly property var found: App.versions.found
    readonly property bool ready: found.path === path && !!found.done
    readonly property var rows: ready ? found.rows : []
    // Once the list shows: an item that isn't visible yet can't take the keyboard.
    onRowsChanged: if (rows.length > 0) Qt.callLater(takeKeys)
    function takeKeys() { list.forceActiveFocus(); }
    readonly property var picked: rows[list.currentIndex] || null
    readonly property string name: path.slice(path.lastIndexOf("/") + 1)
    readonly property string folder: App.fs.parentOf(path)
    readonly property bool writable: folder !== "" && App.fs.isWritableDir(folder)

    /// Below a version's date: "3.4 KB, in the snapshot of 4 Dec 2026, 14:05 (timeline)".
    function keptText(v) {
        const note = v.note ? " (" + v.note + ")" : "";
        if (v.dir)
            return "Snapshot " + v.snapshot + note;
        return Logic.formatSize(v.size, false) + ", in " + (v.taken ? "the snapshot of " + Logic.formatFullDate(v.taken) : "snapshot " + v.snapshot) + note;
    }
    function look() { App.versions.look(page.path); }
    function open() {
        if (!picked)
            return;
        if (picked.dir)
            acts.pane.go(picked.path);
        else if (!App.opener.open([picked.path], App.props.info(picked.path).mime) && !acts.clip.openExternally(picked.path))
            acts.report("Couldn't open “" + name + "”. No app is set to open it.");
        finished();
    }
    function copyOut() {
        acts.jobs.copyAs(picked.path, folder, App.versions.datedName(name, picked.dir, picked.dir ? picked.taken : picked.modified));
        finished();
    }
    function putBack() {
        acts.jobs.putBack(picked.path, folder);
        finished();
    }

    spacing: Theme.gap
    Component.onCompleted: look()
    Component.onDestruction: App.versions.stop()

    // Opened to the person as administrator: look again.
    Connections {
        target: App.admin
        function onFinished(error, folder) {
            if (error === "" && page.found.state === "locked")
                page.look();
        }
    }

    Txt {
        Layout.fillWidth: true
        visible: text !== ""
        muted: true
        wrapMode: Text.Wrap
        text: !page.ready ? "Looking through the snapshots…"
            : page.found.state === "none" ? "This drive has no snapshots, so there is nothing earlier to show. Snapper makes them on a Btrfs drive."
            : page.found.state === "same" ? "The snapshots of this drive hold no earlier version that is different."
            : page.found.state === "locked" ? "This drive has snapshots, but only the administrator may look in them. You can be let in once and for all: you then see in them what you could see at the time, and change nothing."
            : ""
    }
    Btn {
        visible: page.ready && page.found.state === "locked" && App.admin.available
        enabled: !App.admin.working
        text: "Let me look in them…"
        onClicked: App.admin.run("snapshots", [page.found.store], page.folder)
    }
    ListView {
        id: list
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(contentHeight, 280)
        visible: page.rows.length > 0
        model: page.rows
        clip: true
        spacing: 2
        activeFocusOnTab: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar { policy: list.contentHeight > list.height ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
        Accessible.role: Accessible.List
        Accessible.name: "Earlier versions"
        Keys.onReturnPressed: page.open()
        Keys.onEnterPressed: page.open()
        delegate: UqPick {
            id: row
            required property var modelData
            required property int index
            // A file is told apart by when it was changed, a folder by when it was kept.
            readonly property real when: modelData.dir ? modelData.taken : modelData.modified
            readonly property string title: when > 0 ? Logic.formatFullDate(when) : "Snapshot " + modelData.snapshot
            readonly property string kept: page.keptText(modelData)
            width: list.width
            height: words.implicitHeight + 12
            selected: list.currentIndex === index
            focused: list.activeFocus && selected
            hovered: mouse.containsMouse
            Accessible.role: Accessible.ListItem
            Accessible.name: title + ", " + kept
            Accessible.selected: selected
            Column {
                id: words
                anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 10 }
                Txt { width: parent.width; text: row.title; color: row.ink; elide: Text.ElideRight }
                Txt { width: parent.width; text: row.kept; color: row.inkMuted; small: true; elide: Text.ElideRight }
            }
            // uq-nav: the arrow keys on the list pick, Return opens (Keys.onReturnPressed above)
            MouseArea {
                id: mouse
                anchors.fill: parent
                hoverEnabled: true
                onClicked: { list.currentIndex = row.index; list.forceActiveFocus(); }
                onDoubleClicked: page.open()
            }
        }
    }
    RowLayout {
        visible: page.rows.length > 0
        Layout.fillWidth: true
        Layout.topMargin: Theme.gap
        spacing: Theme.gap
        Btn {
            text: page.picked && page.picked.dir ? "Look inside" : "Open"
            enabled: !!page.picked
            onClicked: page.open()
        }
        Btn {
            text: "Copy out"
            enabled: !!page.picked && page.writable
            ToolTip.text: "A copy beside today's, with the date in its name"
            onClicked: page.copyOut()
        }
        Btn {
            text: "Put back"
            enabled: !!page.picked && page.writable
            ToolTip.text: "Today's goes to the trash. Ctrl+Z brings it back."
            onClicked: page.putBack()
        }
    }
}
