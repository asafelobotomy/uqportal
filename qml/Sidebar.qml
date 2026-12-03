import QtQuick
import QtQuick.Controls
import UqPortal

// Home, Recent (files apps used lately, Open only), the user folders, the user's bookmarks (GTK's bookmarks file, which Dolphin, Nautilus
// and Thunar share too) and the drives. The place that holds the current folder is marked.
Rectangle {
    id: side
    property string current
    property bool showRecent: true
    signal picked(string path)

    color: Theme.surface
    property var places: side.read()
    function read() { return App.fs.places().filter(p => side.showRecent || p.path !== "recent:"); }
    onShowRecentChanged: places = read()

    Connections {
        target: App.ops
        function onBookmarksChanged() { side.places = side.read(); }
    }

    function isCurrent(path) {
        return current === path;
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
            text: section === "bookmarks" ? "Bookmarks" : "Drives"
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
            Accessible.name: modelData.name
            background: Rectangle {
                radius: Theme.radiusControl
                color: side.isCurrent(row.modelData.path) ? Theme.selection : row.hovered ? Theme.hover : "transparent"
                border.color: row.visualFocus ? Theme.accent : "transparent"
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
                    width: row.width - 44
                    text: row.modelData.name
                    font.weight: side.isCurrent(row.modelData.path) ? Font.DemiBold : Font.Normal
                }
            }
            onClicked: side.picked(modelData.path)
        }
    }
}
