import QtQuick
import QtQuick.Controls
import UqPortal

// Show hidden files, sort order and folders first. Each choice is saved, so the next dialog
// (from any app) opens the same way.
Menu {
    id: menu
    readonly property var cfg: App.config

    background: Rectangle {
        implicitWidth: 230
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

    MenuItem {
        text: "Show hidden files\tCtrl+H"
        checkable: true
        checked: menu.cfg.show_hidden === "true"
        onTriggered: App.setConfig("show_hidden", checked ? "true" : "false")
    }
    MenuItem {
        text: "Folders first"
        checkable: true
        checked: menu.cfg.folders_first !== "false"
        onTriggered: App.setConfig("folders_first", checked ? "true" : "false")
    }
    MenuItem {
        text: "Show picture previews"
        checkable: true
        checked: menu.cfg.preview !== "false"
        onTriggered: App.setConfig("preview", checked ? "true" : "false")
    }
    MenuSeparator {}
    Repeater {
        model: [["name", "Sort by name"], ["modified", "Newest first"], ["size", "Largest first"]]
        delegate: MenuItem {
            required property var modelData
            text: modelData[1]
            checkable: true
            checked: menu.cfg.sort === modelData[0]
            onTriggered: App.setConfig("sort", modelData[0])
        }
    }
}
