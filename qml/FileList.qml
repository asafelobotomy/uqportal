import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// The folder's entries: icon, name, size and date. Click selects (Ctrl and Shift add), double
// click or Enter opens a folder or picks the file, right click opens the file menu
// (FileActions.qml), Backspace goes up and typing searches (or, starting with "/" or "~", types
// a location).
Rectangle {
    id: pane
    required property var dialog
    required property var folderModel
    readonly property double now: Date.now()

    color: Theme.bg
    function forceActiveFocus() { view.forceActiveFocus(); }
    function setCurrent(row) { view.currentIndex = row; }

    RowLayout {
        id: header
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.leftMargin: Theme.gapOut + 40
        anchors.rightMargin: Theme.gapOut + 10
        height: 30
        spacing: Theme.gap
        Txt { Layout.fillWidth: true; text: "Name"; muted: true; small: true }
        Txt { Layout.preferredWidth: 80; text: "Size"; muted: true; small: true; horizontalAlignment: Text.AlignRight }
        Txt { Layout.preferredWidth: 96; text: "Modified"; muted: true; small: true; horizontalAlignment: Text.AlignRight }
    }

    ListView {
        id: view
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Theme.gapIn
        clip: true
        model: pane.folderModel
        keyNavigationEnabled: true
        boundsBehavior: Flickable.StopAtBounds
        highlightMoveDuration: 0
        activeFocusOnTab: true
        currentIndex: -1
        Accessible.role: Accessible.List
        Accessible.name: "Files in " + pane.dialog.folder
        ScrollBar.vertical: ScrollBar {}

        // Right click on a row picks it (unless it is already among the picked ones); on empty
        // space it picks nothing. Then the file menu.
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

        onCurrentIndexChanged: if (currentIndex >= 0 && activeFocus && !pane.dialog.selected[currentIndex]) pane.dialog.clickRow(currentIndex, 0)
        Keys.onReturnPressed: pane.dialog.activateRow(currentIndex)
        Keys.onEnterPressed: pane.dialog.activateRow(currentIndex)
        Keys.onPressed: event => {
            if (event.key === Qt.Key_Backspace) {
                pane.dialog.up();
                event.accepted = true;
            } else if (event.text.length === 1 && event.text >= " " && !(event.modifiers & Qt.ControlModifier)) {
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
            readonly property bool picked: !!pane.dialog.selected[index]

            width: ListView.view.width
            height: 34
            hoverEnabled: true
            Accessible.name: name
            Accessible.selected: picked
            background: Rectangle {
                radius: Theme.radiusControl
                color: row.picked ? Theme.selection : row.hovered ? Theme.hover : "transparent"
                border.color: row.ListView.isCurrentItem && view.activeFocus ? Qt.alpha(Theme.accent, 0.8) : "transparent"
            }
            contentItem: RowLayout {
                spacing: Theme.gap
                Image {
                    source: "image://icon/" + row.iconName
                    sourceSize: Qt.size(22, 22)
                    Layout.preferredWidth: 22
                    Layout.preferredHeight: 22
                    Layout.leftMargin: 6
                    opacity: row.hidden ? 0.6 : 1
                }
                Txt {
                    Layout.fillWidth: true
                    text: row.name
                    opacity: row.hidden ? 0.7 : 1
                }
                Txt {
                    Layout.preferredWidth: 80
                    text: Logic.formatSize(row.size, row.isDir)
                    muted: true
                    horizontalAlignment: Text.AlignRight
                }
                Txt {
                    Layout.preferredWidth: 96
                    Layout.rightMargin: 4
                    text: Logic.formatDate(row.modified, pane.now)
                    muted: true
                    horizontalAlignment: Text.AlignRight
                }
            }
            TapHandler {
                acceptedModifiers: Qt.KeyboardModifierMask
                onTapped: (point, button) => {
                    view.forceActiveFocus();
                    view.currentIndex = row.index;
                    pane.dialog.clickRow(row.index, point.modifiers);
                }
                onDoubleTapped: pane.dialog.activateRow(row.index)
            }
        }
    }

    Column {
        anchors.centerIn: parent
        spacing: Theme.gap
        // Nothing while the first rows are on their way (they come within a moment), then a
        // word when a folder is slow to answer.
        visible: view.count === 0 && (!pane.folderModel.loading || pane.folderModel.slow)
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
            text: pane.folderModel.loading ? "Waiting for this folder to answer. A network drive that has gone away can take a while; pick another place meanwhile."
                : pane.folderModel.error !== "" ? pane.folderModel.error
                : pane.folderModel.search !== "" ? "Nothing here matches “" + pane.folderModel.search + "”."
                : pane.dialog.filter ? "No " + pane.dialog.filter.name + " in this folder."
                : pane.dialog.pickFolder ? "No folders in here." : "This folder is empty."
        }
    }
}
