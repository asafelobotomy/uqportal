import QtQuick
import QtQuick.Controls
import UqPortal
import "logic.js" as Logic

// Home, Recent (files apps used lately, Open only), the user folders, the user's bookmarks (GTK's bookmarks file, which Nautilus
// and Thunar share too, not Dolphin) and the drives. The place that holds the current folder is marked.
// Drives come from the disk service (App.drives): one that isn't mounted yet is mounted (or
// unlocked) by a click, and each has an eject button. Network folders and phones come from
// App.network (gvfs): "Connect to…" asks for an address, and a question from the other computer
// (password, "is this computer the right one") is asked here, by the window that started it.
Rectangle {
    id: side
    property string current
    property bool showRecent: true
    /// The file manager lists the trash; a picker has no use for it.
    property bool showTrash: false
    signal picked(string path)
    /// The file manager takes files let go over a place: they go into it.
    property bool takesDrops: false
    signal dropped(var paths, string onto, bool copy)
    /// The file manager offers Rename, Format and Check and repair on a drive's right-click menu.
    property bool manageDrives: false
    /// The file manager offers "Open in new tab" on a place's right-click menu.
    property bool tabs: false
    signal pickedTab(string path)
    /// Something to tell the person: an error, or a note such as “can be pulled out now”.
    signal said(string text, bool error)

    color: Theme.surface
    property var places: side.read()
    readonly property var drives: App.drives
    readonly property var net: App.network
    /// This window started the connection that is running, so its questions are ours to ask.
    property bool connecting: false
    function read() {
        const fixed = App.fs.places().filter(p => (side.showRecent || p.path !== "recent:") && (side.showTrash || p.path !== "trash:"));
        const more = net.list.concat([{ name: "Connect to…", path: "", icon: "network-server", section: "network", connect: true }]);
        if (!drives.available)
            return fixed.concat(more);
        // The disk service knows more than /run/media: also what isn't mounted yet.
        return fixed.filter(p => p.section !== "drives" || p.path === "/").concat(drives.list, more);
    }
    /// Connects a network address; the folder is shown once it answers.
    function connectTo(address) {
        connecting = true;
        net.open(address);
    }
    function open(place) {
        if (place.connect)
            netPop.askAddress(a => side.connectTo(a));
        else if (place.network && !place.mounted)
            side.connectTo(place.id);
        else if (!place.id || place.mounted)
            side.picked(place.path);
        else if (place.locked)
            pass.ask(place.name, p => drives.unlock(place.id, p), !!place.bitlocker);
        else
            drives.mount(place.id);
    }
    /// Leaves the drive when this window is in it, so the window isn't what keeps it busy.
    function leave(place) {
        if (place.path && (current === place.path || current.startsWith(place.path + "/")))
            side.picked(App.fs.home);
    }
    function eject(place) {
        leave(place);
        if (place.network)
            net.disconnect(place.id);
        else
            drives.eject(place.id);
    }
    onShowRecentChanged: places = read()

    Connections {
        target: App.ops
        function onBookmarksChanged() { side.places = side.read(); }
    }
    // After a job (into or out of the trash, most of all) the Trash's full or empty bin.
    Connections {
        target: side.showTrash ? App.jobs : null
        function onFinished(error, folder, note) { side.places = side.read(); }
    }

    Connections {
        target: side.drives
        function onChanged() { side.places = side.read(); }
        function onMounted(id, path) { side.picked(path); }
        function onFailed(id, error) { if (error !== "") side.said(error, true); }
        function onSaid(id, text) { side.said(text, false); }
        function onEjected(name, safe) {
            side.said(safe ? "“" + name + "” can be pulled out now." : "“" + name + "” is unmounted.", false);
        }
    }
    Connections {
        target: side.net
        function onChanged() { side.places = side.read(); }
        function onQuestionChanged() {
            if (side.connecting && side.net.question.kind)
                netPop.ask(side.net.question);
        }
        function onOpened(address, path) {
            if (side.connecting)
                side.picked(path);
            side.connecting = false;
        }
        function onFailed(address, error) {
            if (side.connecting && error !== "")
                side.said(error, true);
            side.connecting = false;
        }
        function onDisconnected(name) { side.said("“" + name + "” is disconnected.", false); }
    }
    PassPopup { id: pass }
    DriveMenu {
        id: driveMenu
        onLeaving: d => side.leave(d)
        onOpening: d => side.open(d)
    }
    PlaceMenu {
        id: placeMenu
        tabs: side.tabs
        onOpening: p => side.open(p)
        onOpeningTab: path => side.pickedTab(path)
        onSaid: (text, error) => side.said(text, error)
    }
    NetPopup { id: netPop }
    /// The right-click menu that fits the row: a drive's (file manager only) or a place's.
    function menuFor(place) {
        if (place.id) {
            if (manageDrives && !place.network)
                driveMenu.show(place);
        } else if (!place.connect && place.path) {
            placeMenu.show(place);
        }
    }

    function isCurrent(path) {
        return path !== "" && current === path;
    }

    ListView {
        id: view
        anchors.fill: parent
        anchors.margins: Theme.gapIn + 2
        clip: true
        model: side.places
        spacing: 2
        boundsBehavior: Flickable.StopAtBounds
        section.property: "section"
        section.delegate: Txt {
            required property string section
            width: ListView.view.width
            height: section === "places" ? 0 : 28
            visible: section !== "places"
            leftPadding: 10
            text: section === "bookmarks" ? "Bookmarks" : section === "network" ? "Network" : "Drives"
            muted: true
            small: true
            font.weight: Font.DemiBold
        }
        delegate: ItemDelegate {
            id: row
            required property var modelData
            width: ListView.view.width
            height: 34
            hoverEnabled: true
            readonly property bool busy: !!modelData.id && (side.drives.working === modelData.id || side.net.working === modelData.id)
            Accessible.name: modelData.name
            Accessible.description: modelData.detail || ""
            background: UqPick {
                id: pick
                selected: side.isCurrent(row.modelData.path)
                hovered: row.hovered || dropHere.containsDrag
                focused: row.visualFocus
            }
            contentItem: Row {
                spacing: 10
                leftPadding: 4
                Image {
                    anchors.verticalCenter: parent.verticalCenter
                    source: "image://icon/" + row.modelData.icon
                    sourceSize: Qt.size(20, 20)
                    width: 20
                    height: 20
                }
                Txt {
                    anchors.verticalCenter: parent.verticalCenter
                    width: row.width - 44 - (ejectBtn.visible ? 30 : 0)
                    elide: Text.ElideRight
                    opacity: row.modelData.id && !row.modelData.mounted ? 0.7 : 1
                    text: row.busy ? row.modelData.name + "…" : row.modelData.name
                    color: pick.ink
                    font.weight: side.isCurrent(row.modelData.path) ? Font.DemiBold : Font.Normal
                }
            }
            onClicked: side.open(modelData)
// uq-nav: the Menu key opens the same menu (Keys.onMenuPressed below)
            TapHandler {
                acceptedButtons: Qt.RightButton
                enabled: !row.busy
                onTapped: side.menuFor(row.modelData)
            }
            Keys.onMenuPressed: side.menuFor(modelData)
            DropArea {
                id: dropHere
                anchors.fill: parent
                keys: ["text/uri-list"]
                // Not Recent (a list of files), nor a drive that isn't mounted yet.
                enabled: side.takesDrops && !!row.modelData.path && row.modelData.path !== "recent:"
                onDropped: drop => {
                    const paths = Logic.pathsFromUris(drop.urls.map(u => u.toString()));
                    // Nothing goes into itself.
                    if (paths.length === 0 || paths.indexOf(row.modelData.path) >= 0)
                        return;
                    side.dropped(paths, row.modelData.path, drop.proposedAction === Qt.CopyAction);
                    drop.acceptProposedAction();
                }
            }
            Btn {
                id: ejectBtn
                visible: !!row.modelData.id && row.modelData.canEject && (row.modelData.mounted || row.modelData.removable)
                enabled: !row.busy
                anchors.right: parent.right
                anchors.rightMargin: 2
                anchors.verticalCenter: parent.verticalCenter
                implicitHeight: 28
                iconName: "media-eject"
                readonly property string verb: row.modelData.network ? "Disconnect" : row.modelData.removable ? "Eject" : "Unmount"
                ToolTip.text: verb
                Accessible.name: verb + " " + row.modelData.name
                onClicked: side.eject(row.modelData)
            }
        }
    }
}
