import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "work.js" as Work

// How the folder on show looks, now: the view, the window's layout and the zoom as icons, then
// the sort and the groups. What is chosen once and kept is in Settings (SettingsPopup). Each
// choice is saved, so the next dialog (from any app) opens the same way; the view, sort, groups
// and zoom go with the folder instead when "Remember the view of each folder" is on.
UqMenu {
    id: vm
    width: 290
    /// The file manager window, which can show two folders side by side; null in a picker.
    property var manager: null
    /// The folder on show (Pane.qml): its view comes from App.views.
    property var pane: null
    signal settingsAsked()
    function viewOf(key) { return pane ? pane.viewOf(key) : ""; }
    function setView(key, value) { if (pane) pane.setView(key, value); }

    // A row of the menu that holds icons: Left and Right go along them, Return presses one, and
    // the menu stays open, so the change shows behind it and another can follow.
    component Icons: MenuItem {
        id: row
        property alias choices: icons.choices
        implicitHeight: 40
        implicitWidth: 260
        leftPadding: 10
        rightPadding: 6
        indicator: null
        arrow: null
        background: null
        onActiveFocusChanged: icons.at = -1
        function step(by) { icons.at = Math.max(0, Math.min(choices.length - 1, icons.at + by)); }
        function press() {
            if (icons.at >= 0)
                choices[icons.at].act();
        }
        Keys.onRightPressed: step(1)
        Keys.onLeftPressed: step(icons.at < 0 ? 1 : -1)
        Keys.onReturnPressed: press()
        Keys.onEnterPressed: press()
        Keys.onSpacePressed: press()
        contentItem: RowLayout {
            spacing: 8
            Txt { Layout.preferredWidth: 14 }
            Txt { Layout.fillWidth: true; text: row.text }
            ViewIcons { id: icons }
        }
        // A click beside the icons is not a choice: the menu stays.
        MouseArea { anchors.fill: parent; z: -1 }
    }

    Icons {
        text: "View"
        choices: Work.viewIcons(vm.viewOf("view"), v => vm.setView("view", v))
    }
    Icons {
        text: "Layout"
        visible: !!vm.manager
        height: visible ? implicitHeight : 0
        enabled: visible
        choices: !vm.manager ? [] : [
            { icon: "split", name: "Two folders side by side", keys: "F3", on: vm.manager.split, act: () => vm.manager.toggleSplit() },
            { icon: "tree", name: "Folder tree in the side list", keys: "F7", on: vm.manager.tree, act: () => vm.manager.toggleTree() }
        ]
    }
    Icons {
        text: "Zoom"
        choices: [
            { icon: "smaller", name: "Zoom out", keys: "Ctrl+-", act: () => vm.pane.zoom(-1) },
            { icon: "bigger", name: "Zoom in", keys: "Ctrl++", act: () => vm.pane.zoom(1) }
        ]
    }
    MenuSeparator {}
    UqMenu {
        title: "Sort by"
        Repeater {
            model: Work.SORTS
            delegate: UqMenuItem {
                required property var modelData
                text: modelData[1]
                checkable: true
                checked: vm.viewOf("sort") === modelData[0]
                current: checked
                onTriggered: vm.setView("sort", modelData[0])
            }
        }
        MenuSeparator {}
        UqMenuItem {
            text: "The other way round"
            checkable: true
            checked: vm.viewOf("sort_reverse") === "true"
            onTriggered: vm.setView("sort_reverse", checked ? "true" : "false")
        }
    }
    UqMenu {
        title: "Group by"
        Repeater {
            model: Work.GROUPS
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
        text: "Use the usual view here"
        readonly property bool own: !!vm.pane && App.views.revision >= 0 && App.views.custom(vm.pane.folder)
        visible: own
        height: visible ? implicitHeight : 0
        enabled: visible
        onTriggered: App.views.forget(vm.pane.folder)
    }
    MenuSeparator { visible: !!vm.manager; height: visible ? implicitHeight : 0 }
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
    UqMenuItem { text: "Settings…"; keys: "Ctrl+,"; onTriggered: vm.settingsAsked() }
}
