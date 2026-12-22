import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// Quick look: Space on a file shows it large, over the window, without opening an app: a picture
// whole, a text file's first pages (it scrolls), anything with a thumbnailer (a video, a PDF) as
// its thumbnail, the rest as its icon. The arrow keys go to the next file while it stays open,
// Enter opens the file for real, Space or Esc closes.
Popup {
    id: look
    /// The folder on show (Pane.qml).
    required property var shown
    readonly property var picked: visible ? shown.selectedItems() : []
    readonly property var item: picked.length === 1 ? picked[0] : null
    readonly property bool isPicture: !!item && !item.isDir && item.isImage
    readonly property string text: item && !item.isDir && !item.isImage ? App.fs.textPreview(item.path, 65536, 2000) : ""

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(960, parent.width - 80)
    height: parent.height - 80
    modal: true
    focus: true
    padding: Theme.gapOut
    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.color: Qt.alpha(Theme.border, 0.7)
    }
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.bg, 0.6) }
    onOpened: keys.forceActiveFocus()
    // Nothing (or several things) picked any more: there is nothing to show.
    onItemChanged: if (visible && item === null) close()

    contentItem: FocusScope {
        id: keys
        focus: true
        Accessible.role: Accessible.Dialog
        Accessible.name: look.item ? "Quick look: " + look.item.name : "Quick look"
        Keys.onPressed: event => {
            const row = look.shown.selectedRows()[0];
            if (event.key === Qt.Key_Space || event.key === Qt.Key_Escape) {
                look.close();
            } else if (event.key === Qt.Key_Up || event.key === Qt.Key_Left) {
                look.shown.pickRow(row - 1);
            } else if (event.key === Qt.Key_Down || event.key === Qt.Key_Right) {
                look.shown.pickRow(row + 1);
            } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                look.close();
                look.shown.activateRow(row);
            } else {
                return;
            }
            event.accepted = true;
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: Theme.gap
            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Theme.radiusInner
                color: Theme.surfaceAlt
                clip: true
                Image {
                    id: pic
                    anchors.fill: parent
                    anchors.margins: 8
                    visible: look.isPicture && status === Image.Ready
                    asynchronous: true
                    fillMode: Image.PreserveAspectFit
                    sourceSize: Qt.size(1920, 1920)
                    horizontalAlignment: Image.AlignHCenter
                    verticalAlignment: Image.AlignVCenter
                    source: look.isPicture ? "file://" + look.item.path.split("/").map(encodeURIComponent).join("/") : ""
                }
                UqScrollView {
                    id: page
                    anchors.fill: parent
                    anchors.margins: 10
                    visible: look.text !== ""
                    focusPolicy: Qt.NoFocus
                    contentWidth: availableWidth
                    Text {
                        width: page.availableWidth
                        text: look.text
                        textFormat: Text.PlainText
                        color: Theme.text
                        font.family: Theme.fontMono
                        font.pointSize: Theme.smallSize
                        wrapMode: Text.WrapAnywhere
                    }
                }
                // A video's or a document's thumbnail, else the type's icon.
                Thumb {
                    anchors.centerIn: parent
                    width: Math.min(parent.width, parent.height, 512) - 16
                    height: width
                    visible: !pic.visible && look.text === "" && !!look.item
                    iconName: look.item ? look.item.icon : ""
                    path: look.item && look.item.thumb && !look.isPicture && App.config.thumbnails !== "false" ? look.item.path : ""
                    mime: look.item ? look.item.mime : ""
                    modified: look.item ? look.item.modified : 0
                    game: !!look.item && !!look.item.game
                    art: look.item && look.item.art || ""
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.gap
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Txt {
                        Layout.fillWidth: true
                        text: look.item ? look.item.name : ""
                        elide: Text.ElideMiddle
                        font.weight: Font.DemiBold
                    }
                    Txt {
                        Layout.fillWidth: true
                        text: look.item ? Logic.lookLine(App.fs.typeName(look.item.mime), Logic.formatSize(look.item.size, look.item.isDir),
                                                         Logic.formatDate(look.item.modified, Date.now())) : ""
                        muted: true
                        small: true
                    }
                }
                Txt { text: "↑ ↓ next · Enter opens · Space closes"; muted: true; small: true }
            }
        }
    }
}
