import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// Shortcuts for apps' right-click entries (Dolphin's service menu shortcuts): every installed
// entry with a field for its keys. Type them ("Ctrl+Alt+K", "F9") and press Return; an empty
// field takes them off. Tab moves between entries. The keys then run the entry on what is picked
// (or the folder) and show beside it in the Actions menu.
Popup {
    id: pop
    property var entries: []
    property string problem: ""

    function show(list) {
        entries = list;
        problem = "";
        open();
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(560, parent.width - 40)
    height: Math.min(520, parent.height - 40)
    modal: true
    focus: true
    padding: Theme.gapOut
    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.color: Qt.alpha(Theme.border, 0.7)
    }
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.bg, 0.5) }

    contentItem: ColumnLayout {
        spacing: Theme.gap
        Txt { text: "Shortcuts for actions"; font.weight: Font.DemiBold }
        Txt {
            Layout.fillWidth: true
            text: pop.entries.length === 0 ? "No app has added right-click entries yet."
                : "Type keys such as Ctrl+Alt+K or F9 and press Return. Leave a field empty for none."
            muted: true
            small: true
            wrapMode: Text.WordWrap
        }
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: pop.entries
            spacing: 4
            ScrollBar.vertical: UqScrollBar {}
            delegate: RowLayout {
                id: row
                required property var modelData
                width: list.width - Math.max(12, list.ScrollBar.vertical.room)
                spacing: Theme.gap
                Image {
                    source: "image://icon/" + (row.modelData.icon || "system-run")
                    sourceSize: Qt.size(20, 20)
                }
                Txt {
                    Layout.fillWidth: true
                    text: row.modelData.submenu ? row.modelData.submenu + " › " + row.modelData.name : row.modelData.name
                    elide: Text.ElideRight
                }
                Field {
                    Layout.preferredWidth: 150
                    readonly property string saved: App.opener.actionKeys[App.opener.actionKey(row.modelData.file, row.modelData.id)] || ""
                    text: saved
                    placeholderText: "None"
                    Accessible.name: "Keys for " + row.modelData.name
                    function save() {
                        if (text.trim() === saved)
                            return;
                        pop.problem = App.opener.setActionKeys(row.modelData.file, row.modelData.id, text);
                        if (pop.problem !== "")
                            text = saved;
                    }
                    Keys.onReturnPressed: save()
                    Keys.onEnterPressed: save()
                    onEditingFinished: save()
                }
            }
        }
        Txt {
            Layout.fillWidth: true
            visible: pop.problem !== ""
            text: pop.problem
            color: Theme.error
            wrapMode: Text.WordWrap
            small: true
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Btn { text: "Close"; primary: true; onClicked: pop.close() }
        }
    }
}
