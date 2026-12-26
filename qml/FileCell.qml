import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// One file in the list or the grid (FileList.qml): its icon or thumbnail, name and columns, as a
// line of the list or a tile of the grid. A click picks it (Ctrl and Shift add), a double click
// or Enter opens it, a middle click opens a folder in a tab, and a drag carries the picked files
// out. `file` is its row in FolderModel; the row of the screen it sits in comes from RowModel.
ItemDelegate {
    id: row
    /// The list around it (FileList.qml) and its view.
    required property var list
    required property int file
    // `revision`: the same row may hold another file after a reload that kept the rows.
    readonly property var it: list.folderModel.revision >= 0 ? list.folderModel.get(file) : ({})
    readonly property string name: it.name || ""
    readonly property string path: it.path || ""
    readonly property bool isDir: !!it.isDir
    readonly property bool hidden: name.charAt(0) === "."
    readonly property bool picked: !!list.dialog.selected[file]
    readonly property string where: (list.folderModel.revision >= 0 ? list.folderModel.data(list.folderModel.index(file, 0), 268) : "") || ""
    readonly property string found: (list.folderModel.revision >= 0 ? list.folderModel.data(list.folderModel.index(file, 0), 269) : "") || ""
    readonly property double used: (list.folderModel.revision >= 0 ? list.folderModel.data(list.folderModel.index(file, 0), 267) : "") || 0
    /// What oysterAV flagged this file for ("" when it didn't).
    readonly property string threat: App.scan.available && App.scan.revision >= 0 ? App.scan.threat(path) : ""

    /// The folder's arrow (FileList.branches): how far the row's content starts in, and whether
    /// a click at `x` is on the arrow.
    readonly property int depth: it.depth || 0
    readonly property bool starred: App.keeps.revision >= 0 && path !== "" && App.keeps.starred(path)
    function onArrow(x) { return list.branches && isDir && x < 12 + 16 * depth + 18; }
    function toggle() { list.folderModel.setOpen(path, !it.open); }

    hoverEnabled: true
    horizontalPadding: list.grid ? 2 : 12
    verticalPadding: 0
    // The current row has the keyboard (the list gives it), and as a button it would take
    // Space for a click: Space is quick look.
    Keys.onSpacePressed: event => {
        if (!(event.modifiers & Qt.ControlModifier))
            list.dialog.quickLook();
        event.accepted = true;
    }
    Accessible.name: name
    Accessible.selected: picked
    // uQ's one look for a choice: picked is solid, under the pointer (or a drop) seen through.
    background: UqPick {
        id: pick
        selected: row.picked
        hovered: row.hovered || row.list.dropRow === row.file
        focused: row.list.current === row.file && row.list.listFocus
        fade: false
    }
    contentItem: row.list.grid ? tile : line
    // The grid's cell: a big thumbnail (or icon) over the name, two lines at most.
    readonly property Item tile: ColumnLayout {
        visible: row.list.grid
        spacing: 4
        Thumb {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 4
            Layout.preferredWidth: row.list.iconPx
            Layout.preferredHeight: row.list.iconPx
            iconName: row.it.icon || ""
            path: row.list.thumbs && row.it.thumb ? row.path : ""
            mime: row.it.mime || ""
            modified: row.it.modified || 0
            game: !!row.it.game
            art: row.it.art || ""
            dim: row.hidden
            link: !!row.it.isLink
            broken: !!row.it.broken
        }
        Txt {
            Layout.fillWidth: true
            Layout.fillHeight: !holds.visible
            Layout.leftMargin: 2
            Layout.rightMargin: 2
            text: row.name
            color: row.threat !== "" && !row.picked ? Theme.error : pick.ink
            small: true
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignTop
            wrapMode: Text.WrapAtWordBoundaryOrAnywhere
            maximumLineCount: 2
            elide: Text.ElideMiddle
            opacity: row.hidden ? 0.7 : 1
        }
        // How much a folder holds, right under its name.
        Txt {
            id: holds
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: -4
            visible: text !== ""
            text: row.list.grid ? row.list.holds(row.it) : ""
            color: pick.inkMuted
            small: true
            font.pointSize: Theme.smallSize * 0.9
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignTop
        }
    }
    readonly property Item line: RowLayout {
        visible: !row.list.grid
        spacing: Theme.gap
        // A folder's arrow: › closed, ⌄ open. A click on it, or Right and Left, opens and closes.
        Txt {
            visible: row.list.branches
            Layout.preferredWidth: 14
            Layout.leftMargin: 16 * row.depth
            horizontalAlignment: Text.AlignHCenter
            text: !row.isDir ? "" : row.it.open ? "⌄" : "›"
            color: pick.inkMuted
        }
        Thumb {
            Layout.preferredWidth: row.list.iconPx
            Layout.preferredHeight: row.list.iconPx
            Layout.leftMargin: row.list.branches ? 0 : 6
            iconName: row.it.icon || ""
            path: row.list.thumbs && row.it.thumb ? row.path : ""
            mime: row.it.mime || ""
            modified: row.it.modified || 0
            game: !!row.it.game
            art: row.it.art || ""
            dim: row.hidden
            link: !!row.it.isLink
            broken: !!row.it.broken
        }
        GitDot { visible: row.list.dialog.dotsOn && row.list.manager; state: row.isDir ? row.list.dialog.gitDots[row.name] || "" : "" }
        Txt {
            Layout.fillWidth: !row.where && !row.found && row.threat === ""
            Layout.maximumWidth: parent.width * 0.6
            text: row.name
            color: row.threat !== "" && !row.picked ? Theme.error : pick.ink
            elide: Text.ElideMiddle
            opacity: row.hidden ? 0.7 : 1
        }
        Txt { visible: row.starred; text: "★"; color: row.picked ? pick.ink : Theme.accent; small: true; Accessible.name: "Starred" }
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
            text: row.list.trash ? "from " + Logic.tilde(row.where, App.fs.home) : Logic.findText(row.where, row.found)
            color: pick.inkMuted
            small: true
            elide: row.found !== "" ? Text.ElideRight : Text.ElideLeft
        }
        Repeater {
            model: row.list.cols
            Txt {
                required property var modelData
                Layout.preferredWidth: modelData.width
                Layout.rightMargin: modelData.key === row.list.cols[row.list.cols.length - 1].key ? 4 : 0
                text: row.list.cellText(modelData.key, row)
                color: pick.inkMuted
                font.family: modelData.mono ? Theme.fontMono : Theme.fontUi
                horizontalAlignment: modelData.right ? Text.AlignRight : Text.AlignLeft
                elide: Text.ElideRight
            }
        }
    }
// uq-nav: the arrows move (Right and Left open and close a folder in place), Shift picks more, Return opens (FileList's Keys)
    TapHandler {
        acceptedModifiers: Qt.KeyboardModifierMask
        // Ctrl and Shift as they were when the button went down: the point the tap
        // hands over doesn't carry them.
        property int mods: 0
        onPressedChanged: if (pressed) mods = point.modifiers
        onTapped: p => {
            row.list.takeKeys();
            row.list.current = row.file;
            row.list.dialog.clickRow(row.file, mods);
            if (row.onArrow(p.position.x))
                return row.toggle();
            // The file manager can open with one click; Ctrl and Shift still only pick.
            if (row.list.manager && mods === 0 && App.config.single_click === "true")
                row.list.dialog.activateRow(row.file);
        }
        onDoubleTapped: p => {
            // Two clicks on a folder's arrow opened and closed it already.
            if (!row.onArrow(p.position.x) && !(row.list.manager && App.config.single_click === "true"))
                row.list.dialog.activateRow(row.file);
        }
    }
// uq-nav: "Open in new tab" in the Menu key's menu does the same
    TapHandler {
        acceptedButtons: Qt.MiddleButton
        onTapped: row.list.dialog.openInTab(row.file)
    }
    // Drag the picked files (or this one) out to another app, as file:// URIs: a chat,
    // an editor, Dolphin. From the file manager the drag may also move them (onto a folder,
    // another tab's window).
    DragHandler {
        target: null
        // With the right button the file manager asks at the drop: Move, Copy or Link here.
        acceptedButtons: row.list.manager ? Qt.LeftButton | Qt.RightButton : Qt.LeftButton
        enabled: !row.list.dialog.inArchive
        onActiveChanged: {
            if (!active)
                return;
            const asks = !!(centroid.pressedButtons & Qt.RightButton);
            if (!row.picked) {
                row.list.current = row.file;
                row.list.dialog.clickRow(row.file, 0);
            }
            // Run from the list, not from this row: the folder may be read again
            // while the files are in the air, and that takes the row away.
            row.list.startDrag(row.file, asks);
        }
    }
}
