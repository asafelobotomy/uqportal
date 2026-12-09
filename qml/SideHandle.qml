import QtQuick
import QtQuick.Layouts
import QtCore
import UqPortal

// The line between the side list and the files: drag it to make the side list wider or narrower.
// The width is kept for the next window (picker and file manager share it). Double-click goes
// back to the usual width.
Item {
    id: handle
    /// The side list this handle sizes.
    required property Item side
    readonly property int usual: 196
    Layout.fillHeight: true
    implicitWidth: 7
    z: 1

    Settings {
        id: kept
        location: StandardPaths.writableLocation(StandardPaths.GenericConfigLocation) + "/uqportal/window.conf"
        category: "side"
        property int width: handle.usual
    }
    Component.onCompleted: handle.side.Layout.preferredWidth = Math.max(140, Math.min(380, kept.width))

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        width: drag.containsMouse || drag.pressed ? 3 : 1
        height: parent.height
        color: drag.containsMouse || drag.pressed ? Qt.alpha(Theme.accent, 0.6) : Qt.alpha(Theme.border, 0.5)
        Behavior on width { NumberAnimation { duration: Theme.motionFast } }
    }
    MouseArea {
        id: drag
        anchors.fill: parent
        anchors.leftMargin: -2
        anchors.rightMargin: -2
        hoverEnabled: true
        cursorShape: Qt.SplitHCursor
        property real from
        property real startWidth
        onPressed: m => { from = mapToItem(null, m.x, 0).x; startWidth = handle.side.width; }
        onPositionChanged: m => {
            if (!pressed)
                return;
            const w = Math.round(Math.max(140, Math.min(380, startWidth + mapToItem(null, m.x, 0).x - from)));
            handle.side.Layout.preferredWidth = w;
        }
        onReleased: kept.width = handle.side.Layout.preferredWidth
        onDoubleClicked: { handle.side.Layout.preferredWidth = handle.usual; kept.width = handle.usual; }
    }
    Accessible.role: Accessible.Separator
    Accessible.name: "Side list width"
}
