import QtQuick
import QtQuick.Controls
import UqPortal

// Show hidden files, sort order and folders first. Each choice is saved, so the next dialog
// (from any app) opens the same way.
UqMenu {
    id: menu
    readonly property var cfg: App.config

    UqMenuItem {
        text: "Show hidden files"
        keys: "Ctrl+H"
        checkable: true
        checked: menu.cfg.show_hidden === "true"
        onTriggered: App.setConfig("show_hidden", checked ? "true" : "false")
    }
    UqMenuItem {
        text: "Folders first"
        checkable: true
        checked: menu.cfg.folders_first !== "false"
        onTriggered: App.setConfig("folders_first", checked ? "true" : "false")
    }
    UqMenuItem {
        text: "Show previews"
        checkable: true
        checked: menu.cfg.preview !== "false"
        onTriggered: App.setConfig("preview", checked ? "true" : "false")
    }
    MenuSeparator {}
    Repeater {
        model: [["name", "Sort by name"], ["modified", "Newest first"], ["size", "Largest first"]]
        delegate: UqMenuItem {
            required property var modelData
            text: modelData[1]
            checkable: true
            checked: menu.cfg.sort === modelData[0]
            onTriggered: App.setConfig("sort", modelData[0])
        }
    }
}
