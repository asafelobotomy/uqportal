import QtQuick
import QtQuick.Controls
import UqPortal

// List or grid, thumbnails, show hidden files, sort order and folders first. Each choice is saved, so the next dialog
// (from any app) opens the same way.
UqMenu {
    id: menu
    readonly property var cfg: App.config
    /// The file manager window, which can show two folders side by side; null in a picker.
    property var manager: null

    UqMenuItem {
        text: "List"
        keys: "Ctrl+1"
        checkable: true
        checked: menu.cfg.view !== "grid"
        current: checked
        onTriggered: App.setConfig("view", "list")
    }
    UqMenuItem {
        text: "Grid"
        keys: "Ctrl+2"
        checkable: true
        checked: menu.cfg.view === "grid"
        current: checked
        onTriggered: App.setConfig("view", "grid")
    }
    UqMenuItem {
        text: "Thumbnails"
        checkable: true
        checked: menu.cfg.thumbnails !== "false"
        onTriggered: App.setConfig("thumbnails", checked ? "true" : "false")
    }
    UqMenuItem {
        text: "Two folders side by side"
        keys: "F3"
        visible: !!menu.manager
        height: visible ? implicitHeight : 0
        checkable: true
        checked: !!menu.manager && menu.manager.split
        onTriggered: menu.manager.toggleSplit()
    }
    MenuSeparator {}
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
        text: "Search subfolders too"
        checkable: true
        checked: menu.cfg.search_below !== "false"
        onTriggered: App.setConfig("search_below", checked ? "true" : "false")
    }
    UqMenuItem {
        text: "Search inside files too"
        checkable: true
        checked: menu.cfg.search_inside === "true"
        onTriggered: App.setConfig("search_inside", checked ? "true" : "false")
    }
    UqMenuItem {
        text: "Preview on hover"
        checkable: true
        checked: menu.cfg.preview !== "false"
        onTriggered: App.setConfig("preview", checked ? "true" : "false")
    }
    MenuSeparator {}
    Repeater {
        model: [["name", "Sort by name"], ["modified", "Newest first"], ["size", "Largest first"], ["type", "Sort by type"]]
        delegate: UqMenuItem {
            required property var modelData
            text: modelData[1]
            checkable: true
            checked: menu.cfg.sort === modelData[0]
            current: checked
            onTriggered: App.setConfig("sort", modelData[0])
        }
    }
    UqMenuItem {
        text: "The other way round"
        checkable: true
        checked: menu.cfg.sort_reverse === "true"
        onTriggered: App.setConfig("sort_reverse", checked ? "true" : "false")
    }
}
