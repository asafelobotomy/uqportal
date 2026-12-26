import QtQuick
import QtQuick.Controls
import QtCore
import UqPortal
import "logic.js" as Logic
import "side.js" as Side

// Home, Recent (files apps used lately, Open only), the user folders, the user's bookmarks (GTK's bookmarks file, which Nautilus
// and Thunar share too, not Dolphin) and the drives. The place that holds the current folder is marked.
// Drives come from the disk service (App.drives): one that isn't mounted yet is mounted (or
// unlocked) by a click, and each has an eject button. Network folders and phones come from
// App.network (gvfs): "Network" asks for an address, and a question from the other computer
// (password, "is this computer the right one") is asked here, by the window that started it.
// Drives show how full they are; any place can be hidden from the list (right-click). The
// file manager can show the folder tree instead (Folders, F7).
Rectangle {
    id: side
    property string current
    property bool showRecent: true
    /// The file manager lists the trash; a picker has no use for it.
    property bool showTrash: false
    signal picked(string path)
    /// The file manager takes files let go over a place: they go into it.
    property bool takesDrops: false
    signal dropped(var paths, string onto, bool copy, bool link)
    /// The file manager offers Rename, Format and Check and repair on a drive's right-click menu.
    property bool manageDrives: false
    /// The file manager offers "Open in new tab" on a place's right-click menu.
    property bool tabs: false
    signal pickedTab(string path)
    /// "Empty trash…" on the Trash's right-click menu; the window asks first.
    signal emptyingTrash()
    /// Something to tell the person: an error, or a note such as “can be pulled out now”.
    signal said(string text, bool error)

    color: Theme.surface
    /// Shows the folder tree instead of the places (file manager only; kept for the next window).
    property bool canTree: false
    property alias tree: kept.tree
    Settings {
        id: kept
        location: StandardPaths.writableLocation(StandardPaths.GenericConfigLocation) + "/uqportal/window.conf"
        category: "side"
        property bool tree: false
    }
    readonly property bool showingTree: canTree && tree
    /// Places hidden from the list (paths, or drive ids), and whether they are on show anyway.
    property var hidden: App.fs.hiddenPlaces()
    property bool showingHidden: false
    function keyOf(place) { return place.id || place.path; }
    function isHidden(place) { return hidden.indexOf(keyOf(place)) >= 0; }
    function hide(place, on) {
        const why = App.fs.setPlaceHidden(keyOf(place), on);
        if (why !== "")
            side.said(why, true);
    }
    property var places: side.read()
    readonly property var drives: App.drives
    readonly property var net: App.network
    /// This window started the connection that is running, so its questions are ours to ask.
    property bool connecting: false
    function read() {
        const fixed = App.fs.places().filter(p => (side.showRecent || (p.path.indexOf("recent:") !== 0 && p.path.indexOf("changed:") !== 0))
                                             && (side.showTrash || p.path !== "trash:"));
        // The disk service knows more than /run/media: also what isn't mounted yet.
        const all = Side.arrange(fixed, drives.available ? drives.list : null, net.list);
        return side.showingHidden ? all : all.filter(p => !!p.connect || hidden.indexOf(keyOf(p)) < 0);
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
    onShowingHiddenChanged: places = read()
    onHiddenChanged: places = read()

    Connections {
        target: App.ops
        function onBookmarksChanged() { side.places = side.read(); }
    }
    // Starred shows once something has a star.
    Connections {
        target: App.keeps
        function onChanged() { side.places = side.read(); }
    }
    Connections {
        target: App.fs
        function onHiddenPlacesChanged() {
            side.hidden = App.fs.hiddenPlaces();
            if (side.hidden.length === 0)
                side.showingHidden = false;
        }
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
        hiddenCount: side.hidden.length
        showingHidden: side.showingHidden
        onHiding: (p, on) => side.hide(p, on)
        onShowingAll: on => side.showingHidden = on
        onLeaving: d => side.leave(d)
        onOpening: d => side.open(d)
    }
    PlaceMenu {
        id: placeMenu
        tabs: side.tabs
        hiddenCount: side.hidden.length
        showingHidden: side.showingHidden
        onHiding: (p, on) => side.hide(p, on)
        onShowingAll: on => side.showingHidden = on
        onOpening: p => side.open(p)
        onEmptying: side.emptyingTrash()
        onOpeningTab: path => side.pickedTab(path)
        onSaid: (text, error) => side.said(text, error)
    }
    NetPopup { id: netPop }
    /// The right-click menu that fits the row: a drive's (file manager only) or a place's.
    function menuFor(place) {
        if (place.connect)
            return;
        if (place.id && manageDrives && !place.network) {
            driveMenu.isHidden = isHidden(place);
            driveMenu.show(place);
        } else {
            placeMenu.isHidden = isHidden(place);
            placeMenu.show(place);
        }
    }

    function isCurrent(path) {
        return path !== "" && current === path;
    }

    FolderTree {
        id: folders
        anchors.fill: parent
        anchors.margins: Theme.gapIn + 2
        visible: side.showingTree
        current: side.current
        onPicked: path => side.picked(path)
        onPickedTab: path => side.pickedTab(path)
    }

    ListView {
        id: view
        visible: !side.showingTree
        anchors.fill: parent
        anchors.margins: Theme.gapIn + 2
        clip: true
        model: side.places
        spacing: 2
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: UqScrollBar {}
        section.property: "section"
        section.delegate: Txt {
            required property string section
            width: ListView.view.width
            height: 28
            leftPadding: 10
            text: Side.HEADINGS[section] || ""
            muted: true
            small: true
            font.weight: Font.DemiBold
        }
        delegate: ItemDelegate {
            id: row
            required property var modelData
            width: ListView.view.width - ListView.view.ScrollBar.vertical.room
            // A drive with its fill and free space below its name is taller.
            height: used >= 0 ? 46 : 34
            hoverEnabled: true
            readonly property bool busy: !!modelData.id && (side.drives.working === modelData.id || side.net.working === modelData.id)
            // How full a mounted drive is; read again when the list is.
            readonly property var cap: (modelData.section === "devices" || modelData.section === "removable") && !!modelData.path ? App.fs.capacity(modelData.path) : ({})
            readonly property real used: Side.usedOf(cap)
            readonly property string freeText: Side.freeText(cap, Logic.formatSize)
            Accessible.name: modelData.name
            Accessible.description: (modelData.detail || "") + (freeText !== "" ? (modelData.detail ? ". " : "") + freeText : "")
            opacity: side.isHidden(modelData) ? 0.5 : 1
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
                    anchors.verticalCenterOffset: row.used >= 0 ? -8 : 0
                    width: row.width - 44 - (ejectBtn.visible ? 30 : 0)
                    elide: Text.ElideRight
                    opacity: row.modelData.id && !row.modelData.mounted ? 0.7 : 1
                    text: row.busy ? row.modelData.name + "…" : row.modelData.name
                    color: pick.ink
                    font.weight: side.isCurrent(row.modelData.path) ? Font.DemiBold : Font.Normal
                }
            }
            // The drive's fill and free space, under its name: red when nine tenths full.
            Column {
                visible: row.used >= 0
                x: 45
                y: 24
                width: row.width - 44 - (ejectBtn.visible ? 30 : 0)
                spacing: 2
                Rectangle {
                    width: parent.width
                    height: 4
                    radius: 2
                    color: Qt.alpha(Theme.border, 0.5)
                    Rectangle {
                        width: parent.width * row.used
                        height: parent.height
                        radius: parent.radius
                        color: row.used >= 0.9 ? Theme.error : Theme.accent
                    }
                }
                Txt {
                    width: parent.width
                    text: row.freeText
                    small: true
                    color: pick.inkMuted
                    elide: Text.ElideRight
                    font.pointSize: Theme.bodySize * 0.8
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
                enabled: side.takesDrops && !!row.modelData.path && row.modelData.path.indexOf("recent:") !== 0 && row.modelData.path.indexOf("changed:") !== 0
                onDropped: drop => {
                    const paths = Logic.pathsFromUris(drop.urls.map(u => u.toString()));
                    // Nothing goes into itself.
                    if (paths.length === 0 || paths.indexOf(row.modelData.path) >= 0)
                        return;
                    side.dropped(paths, row.modelData.path, drop.proposedAction === Qt.CopyAction, drop.proposedAction === Qt.LinkAction);
                    drop.acceptProposedAction();
                }
                // A drag that rests on a place goes there, so the files can go on into a folder in it.
                Timer { interval: 900; running: dropHere.containsDrag && row.modelData.path !== side.current && row.modelData.path !== "trash:"; onTriggered: side.picked(row.modelData.path) }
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
