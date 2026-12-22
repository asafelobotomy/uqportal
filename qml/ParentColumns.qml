import QtQuick
import QtQuick.Controls
import UqPortal
import "columns.js" as Columns

// Folder columns (View › Folder columns, Ctrl+3): the folders above this one side by side, from
// home (or /) down, each with the way taken picked, and the folder itself in the list to their
// right (FileList.qml). A click on a folder in a column goes there; on a file, to its folder
// with the file picked. Only the columns that changed load again when the folder changes.
ListView {
    id: chainView
    /// Pane.qml.
    required property var pane
    /// Off (the list or grid view): no columns, so no folders above are read.
    property bool active: false
    readonly property var chain: active ? Columns.chain(pane.folder, App.fs.home) : []
    readonly property int colW: 200
    /// At most this share of the pane goes to the columns; the rest scroll in from the left.
    readonly property real share: 0.65

    width: chain.length === 0 ? 0 : Math.min(chain.length * colW, Math.max(colW, Math.floor(pane.width * share / colW) * colW))
    visible: chain.length > 0
    orientation: ListView.Horizontal
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    activeFocusOnTab: false
    ScrollBar.horizontal: UqScrollBar {}
    model: ListModel { id: shown }

    // Keeps the columns both chains share; only what differs is made again.
    function sync() {
        let same = 0;
        while (same < shown.count && same < chain.length && shown.get(same).folder === chain[same])
            ++same;
        if (shown.count > same)
            shown.remove(same, shown.count - same);
        for (let i = same; i < chain.length; ++i)
            shown.append({ folder: chain[i] });
        positionViewAtEnd();
    }
    onChainChanged: sync()
    Component.onCompleted: sync()
    onWidthChanged: positionViewAtEnd()

    delegate: Rectangle {
        id: column
        required property string folder
        required property int index
        /// The folder this column leads to: the next column's, or the one on show.
        readonly property string next: index + 1 < chainView.chain.length ? chainView.chain[index + 1] : chainView.pane.folder
        width: chainView.colW
        height: ListView.view.height
        color: Theme.bg
        Rectangle {
            anchors.right: parent.right
            width: 1
            height: parent.height
            color: Qt.alpha(Theme.border, 0.6)
        }
        FolderModel {
            id: entries
            folder: column.folder
            showHidden: App.config.show_hidden === "true"
            foldersFirst: App.config.folders_first !== "false"
            dirsOnly: !!chainView.pane.pickFolder
            onLoaded: rows.positionViewAtIndex(Math.max(0, entries.indexOf(column.next.slice(column.next.lastIndexOf("/") + 1))), ListView.Center)
        }
        ListView {
            id: rows
            anchors.fill: parent
            anchors.rightMargin: 1
            anchors.topMargin: 4
            clip: true
            model: entries
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: UqScrollBar {}
            delegate: Item {
                id: entry
                required property string name
                required property string path
                required property bool isDir
                required property string iconName
                width: rows.width - rows.ScrollBar.vertical.room
                height: 28
                readonly property bool onWay: path === column.next
                UqPick {
                    id: pick
                    anchors.fill: parent
                    anchors.leftMargin: 4
                    anchors.rightMargin: 4
                    selected: entry.onWay
                    hovered: hover.hovered
                    focused: false
                }
                HoverHandler { id: hover }
                Image {
                    id: icon
                    x: 10
                    anchors.verticalCenter: parent.verticalCenter
                    source: "image://icon/" + (entry.iconName || "text-x-generic")
                    sourceSize: Qt.size(16, 16)
                    width: 16
                    height: 16
                    opacity: entry.isDir ? 1 : 0.7
                }
                Txt {
                    anchors.left: icon.right
                    anchors.leftMargin: 6
                    anchors.right: arrow.left
                    anchors.verticalCenter: parent.verticalCenter
                    elide: Text.ElideMiddle
                    text: entry.name
                    color: entry.isDir ? pick.ink : pick.inkMuted
                    font.weight: entry.onWay ? Font.DemiBold : Font.Normal
                }
                Txt {
                    id: arrow
                    anchors.right: parent.right
                    anchors.rightMargin: 10
                    anchors.verticalCenter: parent.verticalCenter
                    visible: entry.isDir
                    text: "›"
                    color: pick.inkMuted
                }
// uq-nav: Backspace or Alt+Up goes up through these folders, and typing a path (Ctrl+L) goes anywhere in them
                TapHandler {
                    onTapped: {
                        if (entry.isDir) {
                            chainView.pane.go(entry.path);
                        } else {
                            chainView.pane.keep = [entry.path];
                            chainView.pane.go(column.folder);
                        }
                    }
                }
            }
        }
    }
}
