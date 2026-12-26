import QtQuick
import QtQuick.Controls
import QtCore
import UqPortal
import "logic.js" as Logic
import "work.js" as Work
import "columns.js" as Columns

// The folder's entries, as a list (icon or small thumbnail, name and the chosen columns) or as a
// grid of thumbnails (Ctrl+1 / Ctrl+2), in groups under headings when the view menu's Group by asks.
// One ListView of screen rows (RowModel: a file per row in the list, as many as fit in the
// grid) with a FileCell per file. Ctrl+wheel, Ctrl++ and Ctrl+- zoom, Ctrl+0 goes back.
// Click selects (Ctrl and Shift add), double click or Enter opens a folder or picks the file,
// right click opens the file menu (FileActions.qml), Backspace goes up and typing searches (or,
// starting with "/" or "~", types a location).
Rectangle {
    id: pane
    required property var dialog
    required property var folderModel
    /// What "today" and "5 min ago" are measured from: moved on each minute, so dates don't go stale.
    property double now: Date.now()
    Timer { interval: 60000; repeat: true; running: true; onTriggered: pane.now = Date.now() }
    readonly property bool grid: dialog.viewOf("view") === "grid"
    readonly property bool recent: dialog.folder.indexOf("recent:") === 0 || dialog.folder.indexOf("changed:") === 0
    readonly property bool trash: dialog.folder === "trash:"
    /// Recent and the trash are lists in their own order (newest first), not sorted by a column.
    readonly property bool starredPlace: dialog.folder === "starred:"
    readonly property bool listed: recent || trash || starredPlace
    /// In the list a folder's arrow (or Right) opens it in place: not in a search or a list place.
    readonly property bool branches: !grid && !listed && App.config.expand !== "false" && dialog.folder.charAt(0) === "/"
                                     && folderModel.search === "" && !folderModel.narrowed
    /// Right opens the folder the keyboard is on (or steps into an open one); Left closes it,
    /// or goes to the folder a row sits in.
    function branchKey(key, at) {
        const it = folderModel.get(at);
        if (!branches || !it.name)
            return;
        if (key === Qt.Key_Right && it.isDir && !it.open)
            folderModel.setOpen(it.path, true);
        else if (key === Qt.Key_Right && it.isDir && at + 1 < folderModel.count && folderModel.get(at + 1).depth > it.depth)
            moveTo(at + 1, 0);
        else if (key === Qt.Key_Left && it.isDir && it.open)
            folderModel.setOpen(it.path, false);
        else if (key === Qt.Key_Left && it.depth > 0)
            moveTo(folderModel.parentRow(at), 0);
    }
    readonly property bool thumbs: App.config.thumbnails !== "false"
    readonly property bool manager: !!dialog.host.manager
    /// The folder row files are being dragged over (-1: none); a drop goes into it.
    property int dropRow: -1
    /// The file row the keyboard is on (-1: none).
    property int current: -1

    readonly property int zoomAt: Columns.zoomStep(dialog.viewOf(grid ? "zoom_grid" : "zoom_list"))
    readonly property int iconPx: grid ? Columns.GRID_THUMB[zoomAt] : Columns.LIST_ICON[zoomAt]
    // What the scroll bar leaves for the rows.
    readonly property real rowW: view.width - view.ScrollBar.vertical.room
    readonly property int perRow: grid ? Math.max(1, Math.floor(rowW / Columns.GRID_CELL[zoomAt])) : 1
    readonly property real cellW: Math.floor(rowW / perRow)
    readonly property real cellH: grid ? Columns.GRID_THUMB[zoomAt] + (sizes ? 58 : 44) : Columns.LIST_ROW[zoomAt]
    readonly property int headH: 30
    /// The columns after the name that fit (Settings › Columns), each with its width.
    readonly property var cols: grid ? [] : Columns.fitting(App.config.columns || Columns.USUAL,
        JSON.parse(kept.widths || "{}"), rowW - 40, 200)
    Settings {
        id: kept
        location: StandardPaths.writableLocation(StandardPaths.GenericConfigLocation) + "/uqportal/window.conf"
        category: "columns"
        property string widths: "{}"
    }
    /// A column's width (0: back to its usual one).
    function setWidth(key, w) {
        const all = JSON.parse(kept.widths || "{}");
        if (w > 0)
            all[key] = Math.max(40, Math.min(600, w));
        else
            delete all[key];
        kept.widths = JSON.stringify(all);
    }
    /// Folders say how much they hold (App.sizes), in the file manager.
    readonly property bool sizes: manager && App.sizes.on
    /// "4.2 GB" for a folder, once that is known; "" for anything else.
    function holds(it) {
        if (!sizes || !it.isDir || it.isLink || App.sizes.revision < 0)
            return "";
        const sum = App.sizes.of(it.path);
        return Work.holds(sum, Logic.formatSize(sum.bytes, false));
    }
    /// What a column says for a file (FileCell.qml).
    function cellText(key, cell) {
        const m = folderModel, at = m.index(cell.file, 0);
        switch (key) {
        case "type": return Columns.typeCell(App.fs.typeName(cell.it.mime || ""), !!cell.it.isLink, !!cell.it.broken);
        case "size": return holds(cell.it) || Columns.sizeCell(Logic.formatSize(cell.it.size || 0, cell.isDir), cell.isDir, cell.it.count);
        case "modified": return Logic.formatDate(listed && !starredPlace ? cell.used : cell.it.modified, now);
        case "created": { const c = m.data(at, 271); return c > 0 ? Logic.formatDate(c, now) : "—"; }
        case "owner": return m.data(at, 272) || "";
        case "perms": return m.data(at, 273) || "";
        }
        return "";
    }
    function zoom(step) {
        const key = grid ? "zoom_grid" : "zoom_list";
        const z = step === 0 ? 1 : Math.max(0, Math.min(4, zoomAt + step));
        if (step === 0 || z !== zoomAt)
            dialog.setView(key, String(z));
    }

    color: Theme.bg
    function forceActiveFocus() { view.forceActiveFocus(); }
    function takeKeys() { view.forceActiveFocus(); }
    /// The list has the keyboard.
    readonly property bool listFocus: view.activeFocus
    function setCurrent(row) {
        current = row;
        if (row >= 0)
            view.positionViewAtIndex(rows.rowOf(row), ListView.Contain);
    }
    /// The file row at a point of this pane, or -1.
    function fileAt(x, y) {
        const cx = x - view.x + view.contentX, cy = y - view.y + view.contentY;
        if (x < view.x || y < view.y || x >= view.x + view.width || y >= view.y + view.height)
            return -1;
        const it = view.itemAt(cx, cy);
        if (!it || it.first === undefined)
            return -1;
        const col = Math.floor((cx - it.x) / cellW);
        return col >= 0 && col < it.cells ? it.first + col : -1;
    }
    /// The file:// URIs a drag from `row` carries: every picked file when it is one of them.
    function dragUris(row) {
        const picked = dialog.selected[row] ? dialog.selectedRows() : [row];
        return picked.map(r => Logic.fileUri(folderModel.get(r).path)).join("\r\n");
    }
    function startDrag(row, asks) { Qt.callLater(dragSource.run, dragUris(row), !!asks); }
    /// The folder row at a point of this pane, or -1.
    function folderRowAt(x, y) {
        const r = fileAt(x, y);
        return r >= 0 && folderModel.get(r).isDir ? r : -1;
    }
    /// The keyboard moves to `file`: Shift picks from the anchor to it, Ctrl only moves.
    function moveTo(file, mods) {
        if (file < 0 || file >= folderModel.count)
            return;
        setCurrent(file);
        if (mods & Qt.ShiftModifier)
            dialog.clickRow(file, Qt.ShiftModifier);
        else if (!(mods & Qt.ControlModifier))
            dialog.clickRow(file, 0);
    }

    // Files dropped here. The picker goes to their folder and picks them (Save takes the name
    // too); the file manager moves or copies them in, into the folder row under them if any.
    DropArea {
        anchors.fill: parent
        keys: ["text/uri-list"]
        onPositionChanged: drag => pane.dropRow = pane.manager && !pane.trash ? pane.folderRowAt(drag.x, drag.y) : -1
        onExited: pane.dropRow = -1
        // A drag that rests on a folder opens it, so it can go on to a folder inside.
        Timer {
            objectName: "spring"
            interval: 900
            running: pane.dropRow >= 0
            property int row: pane.dropRow
            onRowChanged: if (running) restart()
            onTriggered: {
                const it = pane.folderModel.get(pane.dropRow);
                pane.dropRow = -1;
                if (it.isDir)
                    pane.dialog.go(it.path);
            }
        }
        onDropped: drop => {
            const row = pane.manager && !pane.trash ? pane.folderRowAt(drop.x, drop.y) : -1;
            pane.dropRow = -1;
            const paths = Logic.pathsFromUris(drop.urls.map(u => u.toString()));
            const onto = row >= 0 ? pane.folderModel.get(row).path : "";
            if (paths.length > 0 && pane.dialog.dropped(paths, onto, drop.proposedAction === Qt.CopyAction, drop.proposedAction === Qt.LinkAction))
                drop.acceptProposedAction();
        }
    }

    // What a drag out of the list comes from. A native drag, run to its end (startDrag returns
    // after the drop), so nothing that changes meanwhile can cancel it.
    Item {
        id: dragSource
        Drag.supportedActions: pane.manager ? Qt.CopyAction | Qt.MoveAction | Qt.LinkAction : Qt.CopyAction
        /// `asks`: dragged with the right button, so the file manager it lands in asks what to do.
        function run(uris, asks) {
            Drag.mimeData = { "text/uri-list": uris };
            App.clipboard.dragAsks = asks && pane.manager;
            Drag.active = true;
            Drag.startDrag(Drag.supportedActions);
            Drag.active = false;
            App.clipboard.dragAsks = false;
        }
    }

    ColumnHead {
        id: header
        list: pane
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: Theme.gapOut + 40 + (pane.branches ? 14 + Theme.gap - 6 : 0)
        anchors.rightMargin: Theme.gapOut + 10 + view.ScrollBar.vertical.room
        height: pane.grid ? 0 : 30
        visible: !pane.grid
    }

    Band { anchors.fill: view; view: view; pane: pane; rows: rows; over: pane; enabled: !pane.recent }
    ListView {
        id: view
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.gapIn
        clip: true
        model: RowModel { id: rows; source: pane.folderModel; columns: pane.perRow }
        cacheBuffer: 400
        // A mouse drag on a file drags the file out (FileCell), not the view: the wheel, the
        // scroll bar and touch still scroll it.
        acceptedButtons: Qt.NoButton
        boundsBehavior: Flickable.StopAtBounds
        activeFocusOnTab: true
        currentIndex: -1
        Accessible.role: Accessible.List
        Accessible.name: "Files in " + pane.dialog.folder
        ScrollBar.vertical: UqScrollBar {}
        WheelHandler {
            target: null
            acceptedModifiers: Qt.ControlModifier
            property real sum: 0
            onWheel: ev => {
                sum += ev.angleDelta.y;
                if (Math.abs(sum) >= 120) {
                    pane.zoom(sum > 0 ? 1 : -1);
                    sum = 0;
                }
            }
        }

        section.property: "group"
        section.criteria: ViewSection.FullString
        section.delegate: Item {
            required property string section
            width: view.width
            height: section === "" ? 0 : pane.headH
            Txt {
                anchors.left: parent.left
                anchors.leftMargin: 8
                anchors.bottom: parent.bottom
                anchors.bottomMargin: 6
                visible: parent.section !== ""
                text: parent.section
                small: true
                font.weight: Font.DemiBold
                muted: true
                Accessible.role: Accessible.Heading
            }
            Rectangle {
                visible: parent.section !== ""
                anchors.bottom: parent.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: 8
                height: 1
                color: Qt.alpha(Theme.border, 0.6)
            }
        }

        // Right click on a file picks it (unless it is already among the picked ones); on empty
        // space it picks nothing. Then the file menu.
// uq-nav: Menu or Shift+F10 opens the same menu for the picked files (FileActions.qml)
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: point => {
                view.forceActiveFocus();
                // From the window's point: point.position is on the scrolled content, not on the view.
                const p = pane.mapFromItem(null, point.scenePosition.x, point.scenePosition.y);
                const row = pane.fileAt(p.x, p.y);
                if (row < 0)
                    pane.dialog.clearSelection();
                else if (!pane.dialog.selected[row]) {
                    pane.current = row;
                    pane.dialog.clickRow(row, 0);
                }
                pane.dialog.actions.openMenu();
            }
        }

        Keys.onReturnPressed: pane.dialog.activateRow(pane.current)
        Keys.onEnterPressed: pane.dialog.activateRow(pane.current)
        Keys.onPressed: event => {
            const k = event.key, mods = event.modifiers;
            const page = Math.max(1, Math.floor(view.height / pane.cellH) - 1);
            const at = pane.current;
            const fresh = at < 0 ? 0 : -1;
            let to = -2;
            if (k === Qt.Key_Down)
                to = fresh === 0 ? 0 : rows.vertical(at, 1);
            else if (k === Qt.Key_Up)
                to = fresh === 0 ? 0 : rows.vertical(at, -1);
            else if (k === Qt.Key_PageDown)
                to = fresh === 0 ? 0 : rows.vertical(at, page);
            else if (k === Qt.Key_PageUp)
                to = fresh === 0 ? 0 : rows.vertical(at, -page);
            else if (k === Qt.Key_Home)
                to = 0;
            else if (k === Qt.Key_End)
                to = pane.folderModel.count - 1;
            else if (pane.grid && k === Qt.Key_Right)
                to = Math.min(pane.folderModel.count - 1, at + 1);
            else if (pane.grid && k === Qt.Key_Left)
                to = Math.max(0, at - 1);
            if (to > -2) {
                pane.moveTo(to, mods);
                event.accepted = true;
            } else if (k === Qt.Key_Left || k === Qt.Key_Right) {
                pane.branchKey(k, at); // in the list a row is one file: the arrows open and close folders
                event.accepted = true;
            } else if (k === Qt.Key_Backspace) {
                pane.dialog.up();
                event.accepted = true;
            } else if (k === Qt.Key_Space && !(mods & Qt.ControlModifier)) {
                pane.dialog.quickLook();
                event.accepted = true;
            } else if (k === Qt.Key_Space) {
                if (at >= 0)
                    pane.dialog.clickRow(at, Qt.ControlModifier);
                event.accepted = true;
            } else if (event.text.length === 1 && event.text >= " " && event.text !== "\x7f" && !(mods & Qt.ControlModifier)) {
                pane.dialog.typeAhead(event.text);
                event.accepted = true;
            }
        }

        delegate: Item {
            id: screenRow
            required property int index
            required property int first
            required property int cells
            width: pane.rowW
            height: pane.cellH
            Repeater {
                model: screenRow.cells
                FileCell {
                    required property int index
                    list: pane
                    file: screenRow.first + index
                    x: index * pane.cellW + (pane.grid ? 3 : 0)
                    y: pane.grid ? 3 : 0
                    width: pane.grid ? pane.cellW - 6 : screenRow.width
                    height: pane.grid ? pane.cellH - 6 : pane.cellH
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
        visible: pane.folderModel.count === 0 && (!pane.folderModel.loading || pane.folderModel.slow)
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
            text: pane.folderModel.searching && (pane.folderModel.search !== "" || pane.folderModel.narrowed) ? (pane.folderModel.searchInside ? "Looking in the folders below and inside files…" : "Looking in the folders below…")
                : pane.folderModel.loading ? "Waiting for this folder to answer. A network drive that has gone away can take a while; pick another place meanwhile."
                : pane.folderModel.error !== "" ? pane.folderModel.error
                : pane.folderModel.search !== "" ? "Nothing here or below matches “" + pane.folderModel.search + "”."
                : pane.folderModel.narrowed ? "Nothing here or below is of that kind, date and size."
                : pane.starredPlace ? "Nothing is starred. Star a file or folder from its right-click menu."
                : pane.trash ? "The trash is empty."
                : pane.dialog.filter ? "No " + pane.dialog.filter.name + " in this folder."
                : pane.dialog.pickFolder ? "No folders in here." : "This folder is empty."
        }
    }
}
