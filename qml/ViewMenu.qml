import QtQuick
import QtQuick.Controls
import UqPortal
import "columns.js" as Columns

// List or grid, zoom, columns, groups, thumbnails, show hidden files, sort order and folders
// first. Each choice is saved, so the next dialog (from any app) opens the same way; the view,
// sort, groups and zoom go with the folder instead when "Remember the view of each folder" is on.
UqMenu {
    id: vm
    readonly property var cfg: App.config
    /// The file manager window, which can show two folders side by side; null in a picker.
    property var manager: null
    /// The folder on show (Pane.qml): its view comes from App.views.
    property var pane: null
    function viewOf(key) { return pane ? pane.viewOf(key) : ""; }
    function setView(key, value) { if (pane) pane.setView(key, value); }
    readonly property bool grid: viewOf("view") === "grid"
    readonly property bool chain: viewOf("view") === "columns"

    UqMenuItem {
        text: "List"
        keys: "Ctrl+1"
        checkable: true
        checked: !vm.grid && !vm.chain
        current: checked
        onTriggered: vm.setView("view", "list")
    }
    UqMenuItem {
        text: "Grid"
        keys: "Ctrl+2"
        checkable: true
        checked: vm.grid
        current: checked
        onTriggered: vm.setView("view", "grid")
    }
    UqMenuItem {
        text: "Folder columns"
        keys: "Ctrl+3"
        checkable: true
        checked: vm.chain
        current: checked
        onTriggered: vm.setView("view", "columns")
    }
    UqMenuItem { text: "Zoom in"; keys: "Ctrl++"; onTriggered: vm.pane.zoom(1) }
    UqMenuItem { text: "Zoom out"; keys: "Ctrl+-"; onTriggered: vm.pane.zoom(-1) }
    UqMenu {
        title: "Columns"
        enabled: !vm.grid
        Repeater {
            model: Columns.ALL
            delegate: UqMenuItem {
                required property var modelData
                readonly property string chosen: vm.cfg.columns || Columns.USUAL
                text: modelData.label
                checkable: true
                checked: chosen.split(",").indexOf(modelData.key) >= 0
                onTriggered: App.setConfig("columns", Columns.toggled(chosen, modelData.key))
            }
        }
    }
    UqMenu {
        title: "Group by"
        Repeater {
            model: [["none", "Nothing"], ["date", "Date"], ["type", "Type"], ["size", "Size"], ["name", "First letter"]]
            delegate: UqMenuItem {
                required property var modelData
                text: modelData[1]
                checkable: true
                checked: (vm.viewOf("group") || "none") === modelData[0]
                current: checked
                onTriggered: vm.setView("group", modelData[0])
            }
        }
    }
    UqMenuItem {
        text: "Thumbnails"
        checkable: true
        checked: vm.cfg.thumbnails !== "false"
        onTriggered: App.setConfig("thumbnails", checked ? "true" : "false")
    }
    UqMenuItem {
        text: "Two folders side by side"
        keys: "F3"
        visible: !!vm.manager
        height: visible ? implicitHeight : 0
        checkable: true
        checked: !!vm.manager && vm.manager.split
        onTriggered: vm.manager.toggleSplit()
    }
    UqMenuItem {
        text: "Folder tree in the side list"
        keys: "F7"
        visible: !!vm.manager
        height: visible ? implicitHeight : 0
        checkable: true
        checked: !!vm.manager && vm.manager.tree
        onTriggered: vm.manager.toggleTree()
    }
    UqMenuItem {
        text: "New window"
        keys: "Ctrl+N"
        visible: !!vm.manager
        height: visible ? implicitHeight : 0
        enabled: visible
        onTriggered: if (vm.manager.files) vm.manager.files.openWindow([vm.manager.folder])
    }
    UqMenuItem {
        text: "Reopen closed tab"
        keys: "Ctrl+Shift+T"
        visible: !!vm.manager
        height: visible ? implicitHeight : 0
        enabled: visible && vm.manager.closedTabs > 0
        onTriggered: vm.manager.reopenTab()
    }
    MenuSeparator {}
    UqMenuItem {
        text: "Show hidden files"
        keys: "Ctrl+H"
        checkable: true
        checked: vm.cfg.show_hidden === "true"
        onTriggered: App.setConfig("show_hidden", checked ? "true" : "false")
    }
    UqMenuItem {
        text: "Folders first"
        checkable: true
        checked: vm.cfg.folders_first !== "false"
        onTriggered: App.setConfig("folders_first", checked ? "true" : "false")
    }
    UqMenuItem {
        text: "Folders open in place in the list"
        checkable: true
        checked: vm.cfg.expand !== "false"
        onTriggered: App.setConfig("expand", checked ? "true" : "false")
    }
    UqMenuItem {
        text: "Search subfolders too"
        checkable: true
        checked: vm.cfg.search_below !== "false"
        onTriggered: App.setConfig("search_below", checked ? "true" : "false")
    }
    UqMenuItem {
        text: "Search inside files too"
        checkable: true
        checked: vm.cfg.search_inside === "true"
        onTriggered: App.setConfig("search_inside", checked ? "true" : "false")
    }
    UqMenuItem {
        text: "Preview on hover"
        checkable: true
        checked: vm.cfg.preview !== "false"
        onTriggered: App.setConfig("preview", checked ? "true" : "false")
    }
    MenuSeparator {}
    Repeater {
        model: [["name", "Sort by name"], ["modified", "Newest first"], ["size", "Largest first"], ["type", "Sort by type"],
                ["created", "Newest made first"], ["ending", "Sort by ending (.jpg, .pdf)"]]
        delegate: UqMenuItem {
            required property var modelData
            text: modelData[1]
            checkable: true
            checked: vm.viewOf("sort") === modelData[0]
            current: checked
            onTriggered: vm.setView("sort", modelData[0])
        }
    }
    UqMenuItem {
        text: "The other way round"
        checkable: true
        checked: vm.viewOf("sort_reverse") === "true"
        onTriggered: vm.setView("sort_reverse", checked ? "true" : "false")
    }
    MenuSeparator {}
    UqMenuItem {
        text: "Remember the view of each folder"
        checkable: true
        checked: vm.cfg.per_folder_view === "true"
        onTriggered: App.setConfig("per_folder_view", checked ? "true" : "false")
    }
    UqMenuItem {
        text: "Use the usual view here"
        readonly property bool own: !!vm.pane && App.views.revision >= 0 && App.views.custom(vm.pane.folder)
        visible: own
        height: visible ? implicitHeight : 0
        enabled: visible
        onTriggered: App.views.forget(vm.pane.folder)
    }
}
