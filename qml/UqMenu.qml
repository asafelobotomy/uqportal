import QtQuick
import QtQuick.Controls
import UqPortal

// A menu in the theme: the view menu and the right-click menu.
Menu {
    id: menu
    padding: 4
    overlap: 2
    // A submenu's own entry, which is only there while the submenu has something in it (an
    // AppsMenu with no entries is empty even when it holds a submenu of its own, as Open with
    // holds Always open with), unless it says `keep`.
    delegate: UqMenuItem {
        keys: "›"
        visible: !!subMenu && subMenu.count > 0 && (subMenu.entries === undefined || subMenu.entries.length > 0 || subMenu.keep === true)
        enabled: visible
        height: visible ? implicitHeight : 0
    }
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
