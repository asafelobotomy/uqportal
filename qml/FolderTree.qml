import QtQuick
import QtQuick.Controls
import QtQml.Models
import UqPortal

// The side list's folder tree (Folders, F7): every folder from / down, opened as you go, with
// the current folder opened up to and marked. A click goes to a folder, the arrow (or Right and
// Left) opens and closes it; Return goes there, the Menu key offers a new tab.
Item {
    id: box
    property string current
    signal picked(string path)
    signal pickedTab(string path)

    DirTree {
        id: dirs
        showHidden: App.config.show_hidden === "true"
        onRowsInserted: follow.restart()
    }
    function nameOf(path) {
        return path === "/" ? "Computer" : path === App.fs.home ? "Home" : path.slice(path.lastIndexOf("/") + 1);
    }
    function iconOf(path) {
        return path === "/" ? "drive-harddisk" : path === App.fs.home ? "user-home" : "folder";
    }
    /// Opens the tree up to the current folder and shows its row.
    function reveal() {
        const at = dirs.indexFor(box.current);
        if (!at.valid)
            return;
        tree.expandToIndex(at);
        const row = tree.rowAtIndex(at);
        if (row < 0)
            return;
        tree.selectionModel.setCurrentIndex(at, ItemSelectionModel.NoUpdate);
        tree.positionViewAtRow(row, TableView.Contain);
    }
    onCurrentChanged: follow.restart()
    onVisibleChanged: if (visible) follow.restart()
    // Rows come in as the folders are read, so the reveal is tried again then.
    Timer {
        id: follow
        interval: 60
        onTriggered: if (box.visible) box.reveal()
    }
    Component.onCompleted: tree.expand(0)

    UqMenu {
        id: menu
        property string path
        UqMenuItem { text: "Open"; onTriggered: box.picked(menu.path) }
        UqMenuItem { text: "Open in new tab"; onTriggered: box.pickedTab(menu.path) }
    }

    TreeView {
        id: tree
        anchors.fill: parent
        clip: true
        model: dirs
        boundsBehavior: Flickable.StopAtBounds
        selectionModel: ItemSelectionModel { model: dirs }
        columnWidthProvider: () => tree.width - tree.ScrollBar.vertical.room
        activeFocusOnTab: true
        Accessible.role: Accessible.Tree
        Accessible.name: "Folders"
        readonly property string at: selectionModel.currentIndex.valid ? dirs.pathFor(selectionModel.currentIndex) : ""
        Keys.onReturnPressed: if (at !== "") box.picked(at)
        Keys.onEnterPressed: if (at !== "") box.picked(at)
        Keys.onMenuPressed: if (at !== "") { menu.path = at; menu.popup(); }
        ScrollBar.vertical: UqScrollBar {}

        delegate: Item {
            id: node
            required property TreeView treeView
            required property bool isTreeNode
            required property bool expanded
            required property bool hasChildren
            required property int depth
            required property int row
            required property string filePath
            required property bool current
            implicitWidth: treeView.width - treeView.ScrollBar.vertical.room
            implicitHeight: 30
            readonly property bool here: filePath === box.current

            UqPick {
                id: pick
                anchors.fill: parent
                anchors.leftMargin: 2
                anchors.rightMargin: 2
                selected: node.here
                hovered: hover.hovered
                focused: node.current && tree.activeFocus
            }
            HoverHandler { id: hover }
            Row {
                anchors.verticalCenter: parent.verticalCenter
                x: 4 + node.depth * 14
                spacing: 6
                Item {
                    id: arrow
                    width: 14
                    height: 30
                    Txt {
                        anchors.centerIn: parent
                        visible: node.hasChildren
                        text: node.expanded ? "▾" : "▸"
                        muted: true
                    }
// uq-nav: Right/Left on the tree open and close the folder (TreeView keys)
                    TapHandler { onTapped: node.treeView.toggleExpanded(node.row) }
                }
                Image {
                    anchors.verticalCenter: parent.verticalCenter
                    source: "image://icon/" + box.iconOf(node.filePath)
                    sourceSize: Qt.size(18, 18)
                    width: 18
                    height: 18
                }
                Txt {
                    anchors.verticalCenter: parent.verticalCenter
                    width: node.width - x - 8
                    elide: Text.ElideRight
                    text: box.nameOf(node.filePath)
                    color: pick.ink
                    font.weight: node.here ? Font.DemiBold : Font.Normal
                }
            }
// uq-nav: Return on the tree goes to the folder (Keys.onReturnPressed above)
            TapHandler {
                gesturePolicy: TapHandler.ReleaseWithinBounds
                onTapped: (point) => {
                    if (point.position.x > 4 + node.depth * 14 + 14)
                        box.picked(node.filePath);
                }
            }
// uq-nav: the Menu key on the tree opens the same menu (Keys.onMenuPressed above)
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: { menu.path = node.filePath; menu.popup(); }
            }
        }
    }
}
