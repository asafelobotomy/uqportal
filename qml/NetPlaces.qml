import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// The Network window's two lists (NetPopup.qml): what the network itself announces (computers
// and shares found by gvfs) and the folders connected before. Enter or a click on a row
// connects to it; Delete on a remembered one, or its ✕, forgets it. Tab walks the rows.
ColumnLayout {
    id: lists
    signal picked(string address)
    readonly property var found: App.network.nearby
    readonly property var before: App.network.servers
    spacing: 2

    component Row: Btn {
        id: row
        required property var modelData
        property bool forgettable: false
        Layout.fillWidth: true
        implicitHeight: 34
        Accessible.name: modelData.name + ", " + modelData.kind
        contentItem: RowLayout {
            spacing: Theme.gap
            Image { source: "image://icon/" + row.modelData.icon; sourceSize: Qt.size(18, 18); Layout.leftMargin: 8 }
            Txt { text: row.modelData.name; elide: Text.ElideMiddle; Layout.fillWidth: true }
            Txt { text: row.modelData.kind; muted: true; small: true; Layout.rightMargin: row.forgettable ? 0 : 8 }
            Btn {
                visible: row.forgettable
                implicitWidth: 26
                implicitHeight: 26
                text: "✕"
                Accessible.name: "Forget " + row.modelData.name
                ToolTip.text: "Forget (Delete)"
                onClicked: App.network.forget(row.modelData.address)
            }
        }
        onClicked: lists.picked(modelData.address)
        Keys.onDeletePressed: if (forgettable) App.network.forget(modelData.address)
    }

    Txt { visible: lists.found.length > 0; text: "On this network"; muted: true; small: true; Layout.topMargin: Theme.gap }
    Repeater {
        model: lists.found
        Row { objectName: "nearby-" + index; required property int index }
    }
    Txt { visible: lists.before.length > 0; text: "Connected before"; muted: true; small: true; Layout.topMargin: Theme.gap }
    Repeater {
        model: lists.before
        Row { objectName: "server-" + index; required property int index; forgettable: true }
    }
}
