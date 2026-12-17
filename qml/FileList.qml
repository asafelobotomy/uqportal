import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// The folder's entries, as a list (icon or small thumbnail, name, size and date) or as a grid of
// thumbnails (App.config.view, Ctrl+1 / Ctrl+2). One GridView does both: in the list its cells
// are a row wide. Click selects (Ctrl and Shift add), double
// click or Enter opens a folder or picks the file, right click opens the file menu
// (FileActions.qml), Backspace goes up and typing searches (or, starting with "/" or "~", types
// a location).
Rectangle {
    id: pane
    required property var dialog
    required property var folderModel
    /// What "today" and "5 min ago" are measured from: moved on each minute, so dates don't go stale.
    property double now: Date.now()
    Timer { interval: 60000; repeat: true; running: true; onTriggered: pane.now = Date.now() }
    readonly property bool grid: App.config.view === "grid"
    readonly property bool recent: dialog.folder === "recent:"
    readonly property bool trash: dialog.folder === "trash:"
    /// Recent and the trash are lists in their own order (newest first), not sorted by a column.
    readonly property bool listed: recent || trash
    readonly property bool thumbs: App.config.thumbnails !== "false"
    readonly property bool manager: !!dialog.host.manager
    /// The file manager, when wide enough, says what each file is.
    readonly property bool showType: manager && !grid && width > 640
    /// The folder row files are being dragged over (-1: none); a drop goes into it.
    property int dropRow: -1

    color: Theme.bg
    function forceActiveFocus() { view.forceActiveFocus(); }
    /// The list has the keyboard.
    readonly property bool listFocus: view.activeFocus
    function setCurrent(row) { view.currentIndex = row; }
    /// The file:// URIs a drag from `row` carries: every picked file when it is one of them.
    function dragUris(row) {
        const rows = dialog.selected[row] ? dialog.selectedRows() : [row];
        return rows.map(r => Logic.fileUri(folderModel.get(r).path)).join("\r\n");
    }
    /// The folder row at a point of this pane, or -1.
    function folderRowAt(x, y) {
        const r = view.indexAt(x - view.x + view.contentX, y - view.y + view.contentY);
        return r >= 0 && folderModel.get(r).isDir ? r : -1;
    }

    // Files dropped here. The picker goes to their folder and picks them (Save takes the name
    // too); the file manager moves or copies them in, into the folder row under them if any.
    DropArea {
        anchors.fill: parent
        keys: ["text/uri-list"]
        onPositionChanged: drag => pane.dropRow = pane.manager && !pane.trash ? pane.folderRowAt(drag.x, drag.y) : -1
        onExited: pane.dropRow = -1
        onDropped: drop => {
            const row = pane.manager && !pane.trash ? pane.folderRowAt(drop.x, drop.y) : -1;
            pane.dropRow = -1;
            const paths = Logic.pathsFromUris(drop.urls.map(u => u.toString()));
            const onto = row >= 0 ? pane.folderModel.get(row).path : "";
            if (paths.length > 0 && pane.dialog.dropped(paths, onto, drop.proposedAction === Qt.CopyAction))
                drop.acceptProposedAction();
        }
    }

    // What a drag out of the list comes from. A native drag, run to its end (startDrag returns
    // after the drop), so nothing that changes meanwhile can cancel it.
    Item {
        id: dragSource
        Drag.supportedActions: pane.manager ? Qt.CopyAction | Qt.MoveAction : Qt.CopyAction
        function run(uris) {
            Drag.mimeData = { "text/uri-list": uris };
            Drag.active = true;
            Drag.startDrag(Drag.supportedActions);
            Drag.active = false;
        }
    }

    // A column's heading; a click sorts by it, and a second click turns that sort round. The
    // sorted column carries an arrow: ↓ for its own direction (A to Z, newest, largest), ↑ reversed.
    component Head: Txt {
        id: head
        property string key
        property string label
        readonly property bool sorted: key !== "" && App.config.sort === key
        readonly property bool reversed: App.config.sort_reverse === "true"
        text: label + (sorted ? (reversed ? " ↑" : " ↓") : "")
        muted: !sorted
        small: true
        font.weight: sorted ? Font.DemiBold : Font.Normal
        Accessible.role: Accessible.ColumnHeader
        Accessible.name: label + (sorted ? (reversed ? ", sorted the other way" : ", sorted") : "")
        UqTapArea {
            anchors.fill: parent
            anchors.margins: -3
            enabled: head.key !== ""
            keys: head.key !== ""
            name: "Sort by " + head.label + (head.sorted ? ", the other way" : "")
            onActivated: {
                if (head.sorted) {
                    App.setConfig("sort_reverse", head.reversed ? "false" : "true");
                } else {
                    App.setConfig("sort", head.key);
                    App.setConfig("sort_reverse", "false");
                }
            }
        }
    }

    RowLayout {
        id: header
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: Theme.gapOut + 40
        anchors.rightMargin: Theme.gapOut + 10
        height: pane.grid ? 0 : 30
        visible: !pane.grid
        spacing: Theme.gap
        Head { Layout.fillWidth: true; label: "Name"; key: pane.listed ? "" : "name" }
        Head { Layout.preferredWidth: 150; visible: pane.showType; label: "Type"; key: pane.listed ? "" : "type" }
        Head { Layout.preferredWidth: 80; label: "Size"; key: pane.listed ? "" : "size"; horizontalAlignment: Text.AlignRight }
        Head { Layout.preferredWidth: 96; label: pane.recent ? "Used" : pane.trash ? "Deleted" : "Modified"; key: pane.listed ? "" : "modified"; horizontalAlignment: Text.AlignRight }
    }

    Band { anchors.fill: view; view: view; pane: pane; over: pane; enabled: !pane.recent }
    GridView {
        id: view
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.gapIn
        clip: true
        model: pane.folderModel
        keyNavigationEnabled: true
        // The list: one cell per row. The grid: as many 116 px columns as fit, sharing the spare.
        readonly property int columns: pane.grid ? Math.max(1, Math.floor(width / 116)) : 1
        cellWidth: Math.floor(width / columns)
        cellHeight: pane.grid ? 132 : 34
        cacheBuffer: 400
        // A mouse drag on a file drags the file out (below), not the view: the wheel, the scroll
        // bar and touch still scroll it.
        acceptedButtons: Qt.NoButton
        boundsBehavior: Flickable.StopAtBounds
        highlightMoveDuration: 0
        activeFocusOnTab: true
        currentIndex: -1
        Accessible.role: Accessible.List
        Accessible.name: "Files in " + pane.dialog.folder
        ScrollBar.vertical: ScrollBar {}

        // Right click on a row picks it (unless it is already among the picked ones); on empty
        // space it picks nothing. Then the file menu.
// uq-nav: Menu or Shift+F10 opens the same menu for the picked files (FileActions.qml)
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: point => {
                view.forceActiveFocus();
                const row = view.indexAt(point.position.x + view.contentX, point.position.y + view.contentY);
                if (row < 0)
                    pane.dialog.clearSelection();
                else if (!pane.dialog.selected[row]) {
                    view.currentIndex = row;
                    pane.dialog.clickRow(row, 0);
                }
                pane.dialog.actions.openMenu();
            }
        }

        // Left and Right mean nothing in the list (its cells are one per row).
        Keys.onLeftPressed: event => event.accepted = !pane.grid
        Keys.onRightPressed: event => event.accepted = !pane.grid
        property bool byClick: false
        onCurrentIndexChanged: if (currentIndex >= 0 && activeFocus && !byClick && !pane.dialog.selected[currentIndex]) pane.dialog.clickRow(currentIndex, 0)
        Keys.onReturnPressed: pane.dialog.activateRow(currentIndex)
        Keys.onEnterPressed: pane.dialog.activateRow(currentIndex)
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Backspace) {
                pane.dialog.up();
                event.accepted = true;
            } else if (event.key === Qt.Key_Space && !(event.modifiers & Qt.ControlModifier)) {
                pane.dialog.quickLook();
                event.accepted = true;
            } else if (event.text.length === 1 && event.text >= " " && event.text !== "\x7f" && !(event.modifiers & Qt.ControlModifier)) {
                pane.dialog.typeAhead(event.text);
                event.accepted = true;
            }
        }

        delegate: ItemDelegate {
            id: row
            required property int index
            required property string name
            required property bool isDir
            required property double size
            required property double modified
            required property string iconName
            required property bool hidden
            required property string path
            required property string mime
            required property bool thumb
            required property double used
            required property string where
            required property string found
            readonly property bool picked: !!pane.dialog.selected[index]
            /// What oysterAV flagged this file for ("" when it didn't).
            readonly property string threat: App.scan.available && App.scan.revision >= 0 ? App.scan.threat(path) : ""

            width: GridView.view.cellWidth - (pane.grid ? 6 : 0)
            height: GridView.view.cellHeight - (pane.grid ? 6 : 0)
            hoverEnabled: true
            // The current row has the keyboard (the view gives it), and as a button it would take
            // Space for a click: Space is quick look.
            Keys.onSpacePressed: event => {
                if (!(event.modifiers & Qt.ControlModifier))
                    pane.dialog.quickLook();
                event.accepted = true;
            }
            Accessible.name: name
            Accessible.selected: picked
            // uQ's one look for a choice: picked is solid, under the pointer (or a drop) seen through.
            background: UqPick {
                id: pick
                selected: row.picked
                hovered: row.hovered || pane.dropRow === row.index
                focused: row.GridView.isCurrentItem && view.activeFocus
                fade: false
            }
            contentItem: pane.grid ? tile : line
            // The grid's cell: a big thumbnail (or icon) over the name, two lines at most.
            readonly property Item tile: ColumnLayout {
                visible: pane.grid
                spacing: 4
                Thumb {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 88
                    Layout.preferredHeight: 88
                    iconName: row.iconName
                    path: pane.thumbs && row.thumb ? row.path : ""
                    mime: row.mime
                    modified: row.modified
                    dim: row.hidden
                }
                Txt {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    text: row.name
                    color: row.threat !== "" && !row.picked ? Theme.error : pick.ink
                    small: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    maximumLineCount: 2
                    elide: Text.ElideMiddle
                    opacity: row.hidden ? 0.7 : 1
                }
            }
            readonly property Item line: RowLayout {
                visible: !pane.grid
                spacing: Theme.gap
                Thumb {
                    Layout.preferredWidth: 22
                    Layout.preferredHeight: 22
                    Layout.leftMargin: 6
                    iconName: row.iconName
                    path: pane.thumbs && row.thumb ? row.path : ""
                    mime: row.mime
                    modified: row.modified
                    dim: row.hidden
                }
                GitDot { visible: pane.dialog.dotsOn && pane.manager; state: row.isDir ? pane.dialog.gitDots[row.name] || "" : "" }
                Txt {
                    Layout.fillWidth: !row.where && !row.found && row.threat === ""
                    Layout.maximumWidth: parent.width * 0.6
                    text: row.name
                    color: row.threat !== "" && !row.picked ? Theme.error : pick.ink
                    elide: Text.ElideMiddle
                    opacity: row.hidden ? 0.7 : 1
                }
                Txt {
                    objectName: "flagged"
                    visible: row.threat !== ""
                    text: Logic.flaggedText(row.threat)
                    color: row.picked ? pick.ink : Theme.error
                    small: true
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                // A find below the folder: where it is. A find inside the file: the line found.
                Txt {
                    Layout.fillWidth: true
                    visible: row.where !== "" || row.found !== ""
                    text: pane.trash ? "from " + Logic.tilde(row.where, App.fs.home) : Logic.findText(row.where, row.found)
                    color: pick.inkMuted
                    small: true
                    elide: row.found !== "" ? Text.ElideRight : Text.ElideLeft
                }
                Txt {
                    Layout.preferredWidth: 150
                    visible: pane.showType
                    text: pane.showType ? App.fs.typeName(row.mime) : ""
                    color: pick.inkMuted
                    elide: Text.ElideRight
                }
                Txt {
                    Layout.preferredWidth: 80
                    text: Logic.formatSize(row.size, row.isDir)
                    color: pick.inkMuted
                    horizontalAlignment: Text.AlignRight
                }
                Txt {
                    Layout.preferredWidth: 96
                    Layout.rightMargin: 4
                    text: Logic.formatDate(pane.recent || pane.trash ? row.used : row.modified, pane.now)
                    color: pick.inkMuted
                    horizontalAlignment: Text.AlignRight
                }
            }
// uq-nav: the arrows move, Ctrl/Shift with them pick more, Return or Enter opens (the view's Keys above)
            TapHandler {
                id: rowTap
                acceptedModifiers: Qt.KeyboardModifierMask
                // Ctrl and Shift as they were when the button went down: the point the tap
                // hands over doesn't carry them.
                property int mods: 0
                onPressedChanged: if (pressed) mods = point.modifiers
                onTapped: {
                    view.forceActiveFocus();
                    // The click says what is picked; moving the current row must not pick again.
                    view.byClick = true;
                    view.currentIndex = row.index;
                    view.byClick = false;
                    pane.dialog.clickRow(row.index, mods);
                    // The file manager can open with one click; Ctrl and Shift still only pick.
                    if (pane.manager && mods === 0 && App.config.single_click === "true")
                        pane.dialog.activateRow(row.index);
                }
                onDoubleTapped: if (!(pane.manager && App.config.single_click === "true")) pane.dialog.activateRow(row.index)
            }
// uq-nav: "Open in new tab" in the Menu key's menu does the same
            TapHandler {
                acceptedButtons: Qt.MiddleButton
                onTapped: pane.dialog.openInTab(row.index)
            }
            // Drag the picked files (or this one) out to another app, as file:// URIs: a chat,
            // an editor, Dolphin. Nautilus's picker lost this (GNOME 49); KDE's has it. From the
            // file manager the drag may also move them (onto a folder, another tab's window).
            DragHandler {
                id: dragger
                target: null
                acceptedButtons: Qt.LeftButton
                enabled: !pane.dialog.inArchive
                onActiveChanged: {
                    if (!active)
                        return;
                    if (!row.picked) {
                        view.currentIndex = row.index;
                        pane.dialog.clickRow(row.index, 0);
                    }
                    // Run from the list, not from this row: the folder may be read again
                    // while the files are in the air, and that takes the row away.
                    Qt.callLater(dragSource.run, pane.dragUris(row.index));
                }
            }
        }
    }

    // Dolphin's preview on hover, small (HoverTip.qml).
    HoverTip { pane: pane; view: view }

    Column {
        anchors.centerIn: parent
        spacing: Theme.gap
        // Nothing while the first rows are on their way (they come within a moment), then a
        // word when a folder is slow to answer.
        visible: view.count === 0 && (!pane.folderModel.loading || pane.folderModel.slow)
                 && !(pane.folderModel.searching && pane.folderModel.search.length < 2)
        width: parent.width * 0.7
        Image {
            anchors.horizontalCenter: parent.horizontalCenter
            source: "image://icon/" + (pane.folderModel.error !== "" ? "dialog-warning"
                : pane.folderModel.loading ? "folder-network" : "folder")
            sourceSize: Qt.size(48, 48)
            opacity: 0.5
        }
        Txt {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            muted: true
            text: pane.folderModel.searching && pane.folderModel.search !== "" ? (pane.folderModel.searchInside ? "Looking in the folders below and inside files…" : "Looking in the folders below…")
                : pane.folderModel.loading ? "Waiting for this folder to answer. A network drive that has gone away can take a while; pick another place meanwhile."
                : pane.folderModel.error !== "" ? pane.folderModel.error
                : pane.folderModel.search !== "" ? "Nothing here or below matches “" + pane.folderModel.search + "”."
                : pane.trash ? "The trash is empty."
                : pane.dialog.filter ? "No " + pane.dialog.filter.name + " in this folder."
                : pane.dialog.pickFolder ? "No folders in here." : "This folder is empty."
        }
    }
}
