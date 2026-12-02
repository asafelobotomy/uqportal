import QtQuick
import QtQuick.Controls
import UqPortal

// A menu in the theme: the view menu and the right-click menu.
Menu {
    id: menu
    padding: 4
    background: Rectangle {
        implicitWidth: 260
        radius: Theme.radius
        color: Theme.surface
        border.color: Qt.alpha(Theme.border, 0.7)
    }
    palette.window: Theme.surface
    palette.windowText: Theme.text
    palette.text: Theme.text
    palette.buttonText: Theme.text
    palette.highlight: Theme.selection
    palette.highlightedText: Theme.text
    palette.light: Theme.overlay
    palette.mid: Theme.border
    font.family: Theme.fontUi
    font.pointSize: Theme.bodySize
}
