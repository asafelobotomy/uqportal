import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// The list of keyboard shortcuts (F1, or Keyboard shortcuts in Settings). Esc closes it; the
// arrow keys, Page Up and Page Down scroll it. What it lists is checked against the Shortcuts
// of the file manager's QML files by tests/gui/keys.test.mjs. Keys you set yourself for menu
// entries (Settings, Right-click menu entries) are not in it.
Popup {
    id: pop
    anchors.centerIn: parent
    modal: true
    focus: true
    padding: 0
    parent: Overlay.overlay
    width: Math.min(560, parent ? parent.width - 40 : 560)
    height: Math.min(660, parent ? parent.height - 40 : 660)
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.bg, 0.5) }
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    onOpened: flick.forceActiveFocus()
    background: Rectangle {
        color: Theme.surface
        radius: Theme.radius
        border.color: Theme.border
    }

    /// Each group: a title and rows of [keys, what they do]. Keys are separated by two spaces.
    readonly property var groups: [
        { title: "Going places", rows: [
            ["Alt+Left  Alt+Right", "Back and forward"],
            ["Alt+Up  Alt+Home", "The folder above, and home"],
            ["Ctrl+L", "Type a place"],
            ["Ctrl+F", "Search"],
            ["Ctrl+Shift+F", "Narrow the search by kind, date or size"],
            ["Ctrl+I", "Show only names that match"],
            ["F5", "Read the folder again"],
            ["Ctrl+D", "Bookmark this folder"]] },
        { title: "Files", rows: [
            ["Ctrl+C  Ctrl+X  Ctrl+V", "Copy, cut and paste"],
            ["Ctrl+A  Ctrl+Shift+A", "Pick everything, and turn the picks around"],
            ["F2", "Rename"],
            ["Del  Shift+Del", "To the trash, and delete for good"],
            ["Ctrl+Z  Ctrl+Shift+Z  Ctrl+Y", "Undo and redo"],
            ["Ctrl+Shift+N", "New folder"],
            ["Alt+Return  Alt+Enter", "Properties"],
            ["Ctrl+E", "Earlier versions of a file or folder"],
            ["Shift+F4", "Open a terminal here"],
            ["Menu  Shift+F10", "The right-click menu"],
            ["Esc", "Let go of the picks"]] },
        { title: "View", rows: [
            ["Ctrl+1  Ctrl+2  Ctrl+3", "List, grid and columns"],
            ["Ctrl++  Ctrl+-  Ctrl+0", "Larger, smaller and usual size"],
            ["Ctrl+H", "Show or hide hidden files"],
            ["F7", "Folder tree in the side list"],
            ["F3", "Two folders side by side"],
            ["F6", "To the other side"]] },
        { title: "Tabs and window", rows: [
            ["Ctrl+T  Ctrl+W", "New tab, close tab"],
            ["Ctrl+Shift+T", "Reopen the tab closed last"],
            ["Ctrl+Tab  Ctrl+PgDown", "Next tab"],
            ["Ctrl+Shift+Tab  Ctrl+PgUp", "Previous tab"],
            ["Ctrl+Shift+PgUp  Ctrl+Shift+PgDown", "Move the tab left or right"],
            ["Ctrl+N", "New window"],
            ["Ctrl+,", "Settings"],
            ["F1", "This list"],
            ["Ctrl+Q", "Quit"]] }
    ]

    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Label {
                textFormat: Text.PlainText
                Layout.fillWidth: true
                Layout.margins: 18
                text: "Keyboard shortcuts"
                font.pointSize: Theme.bodySize + 3
                font.weight: Font.DemiBold
                color: Theme.text
            }
            Btn {
                Layout.rightMargin: 10
                iconName: "window-close"
                Accessible.name: "Close"
                onClicked: pop.close()
            }
        }
        Flickable {
            id: flick
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentHeight: list.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: UqScrollBar {}
            function by(d) {
                contentY = Math.max(0, Math.min(Math.max(0, contentHeight - height), contentY + d));
            }
            Keys.onUpPressed: by(-48)
            Keys.onDownPressed: by(48)
            Keys.onPressed: ev => {
                if (ev.key === Qt.Key_PageDown || ev.key === Qt.Key_PageUp) {
                    by(ev.key === Qt.Key_PageDown ? height - 40 : 40 - height);
                    ev.accepted = true;
                }
            }
            ColumnLayout {
                id: list
                width: flick.width
                spacing: 2
                Repeater {
                    model: pop.groups
                    delegate: ColumnLayout {
                        id: group
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.leftMargin: 18
                        Layout.rightMargin: 22
                        spacing: 2
                        Label {
                            textFormat: Text.PlainText
                            Layout.topMargin: 12
                            Layout.bottomMargin: 4
                            text: group.modelData.title
                            color: Theme.accent
                            font.weight: Font.DemiBold
                        }
                        Repeater {
                            model: group.modelData.rows
                            delegate: RowLayout {
                                id: line
                                required property var modelData
                                Layout.fillWidth: true
                                spacing: 6
                                Accessible.role: Accessible.StaticText
                                Accessible.name: line.modelData[1] + ": " + line.modelData[0].replace(/  /g, ", ")
                                Label {
                                    textFormat: Text.PlainText
                                    Layout.fillWidth: true
                                    text: line.modelData[1]
                                    color: Theme.text
                                    elide: Text.ElideRight
                                }
                                Repeater {
                                    model: line.modelData[0].split("  ")
                                    delegate: Rectangle {
                                        id: chip
                                        required property string modelData
                                        implicitWidth: key.implicitWidth + 14
                                        implicitHeight: key.implicitHeight + 6
                                        radius: 5
                                        color: Theme.surfaceAlt
                                        border.color: Theme.border
                                        Label {
                                            textFormat: Text.PlainText
                                            id: key
                                            anchors.centerIn: parent
                                            text: chip.modelData
                                            color: Theme.text
                                            font.family: Theme.fontMono
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                Item { implicitHeight: 14 }
            }
        }
    }
}
