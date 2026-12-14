import QtQuick
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// The selected file, large: a picture's own image, the start of a text file, otherwise its icon,
// with its name, type and size. Hidden when preview is off or nothing is selected.
Rectangle {
    id: prev
    /// The folder on show (Pane.qml); null in the file manager before its first tab.
    required property var dialog
    required property var folderModel
    readonly property var rows: dialog ? dialog.selectedRows() : []
    // A row picked in a folder that isn't listed yet (a tab just opened) reads as an empty entry: null.
    readonly property var item: {
        const it = rows.length === 1 && folderModel ? folderModel.get(rows[0]) : null;
        return it && it.name ? it : null;
    }
    readonly property string text: item && !item.isDir && !item.isImage && wanted ? App.fs.textPreview(item.path) : ""

    /// Whether there is something to show. A window that also hides the preview for its own
    /// reasons combines with this (`visible: wanted && …`) instead of replacing it.
    readonly property bool wanted: App.config.preview !== "false" && item !== null && !!item.name
    visible: wanted
    color: Theme.surface

    Rectangle {
        anchors.left: parent.left
        width: 1
        height: parent.height
        color: Qt.alpha(Theme.border, 0.5)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.gapOut
        spacing: Theme.gap

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: width * 0.8
            radius: Theme.radiusInner
            color: Theme.surfaceAlt
            clip: true
            Image {
                id: pic
                anchors.fill: parent
                anchors.margins: 6
                visible: prev.item && prev.item.isImage && status === Image.Ready
                // File images load off the GUI thread; theme icons (below) never do.
                asynchronous: true
                fillMode: Image.PreserveAspectFit
                sourceSize: Qt.size(440, 440)
                source: prev.item && prev.item.isImage ? "file://" + prev.item.path.split("/").map(encodeURIComponent).join("/") : ""
            }
            Text {
                anchors.fill: parent
                anchors.margins: 8
                visible: prev.text !== ""
                text: prev.text
                textFormat: Text.PlainText
                color: Theme.text
                font.family: Theme.fontMono
                font.pointSize: Theme.smallSize - 1
                wrapMode: Text.WrapAnywhere
                elide: Text.ElideRight
                clip: true
            }
            Image {
                anchors.centerIn: parent
                visible: !pic.visible && prev.text === ""
                source: prev.item ? "image://icon/" + prev.item.icon : ""
                sourceSize: Qt.size(96, 96)
            }
        }
        Txt {
            Layout.fillWidth: true
            text: prev.item ? prev.item.name : ""
            wrapMode: Text.WrapAnywhere
            maximumLineCount: 3
            font.weight: Font.DemiBold
        }
        Txt {
            Layout.fillWidth: true
            text: prev.item ? [App.fs.typeName(prev.item.mime), Logic.formatSize(prev.item.size, prev.item.isDir)].filter(s => s).join(" · ") : ""
            muted: true
            small: true
        }
        Txt {
            Layout.fillWidth: true
            text: prev.item ? "Modified " + Logic.formatDate(prev.item.modified, Date.now()) : ""
            muted: true
            small: true
        }
        Item { Layout.fillHeight: true }
    }
}
