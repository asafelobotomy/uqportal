import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "extras.js" as Extras

// Properties' "Look" line for a folder: its colour or symbol, picked from the icon theme's
// folders. Kept in the folder's own .directory file, where Dolphin reads it too.
RowLayout {
    id: row
    /// PropsPopup.qml.
    required property var pop
    readonly property string now: pop.info.look || ""
    Layout.fillWidth: true
    spacing: Theme.gap
    Txt { Layout.preferredWidth: 92; Layout.alignment: Qt.AlignTop; Layout.topMargin: 6; text: "Look"; muted: true }
    Flow {
        Layout.fillWidth: true
        spacing: 2
        Repeater {
            model: Extras.LOOKS
            Btn {
                required property var modelData
                objectName: "look-" + (modelData[0] || "usual")
                implicitWidth: 32
                implicitHeight: 32
                iconName: modelData[0] || "folder"
                checked: row.now === modelData[0]
                ToolTip.text: modelData[1]
                Accessible.name: modelData[1] + " folder"
                Rectangle { anchors.fill: parent; radius: Theme.radius; color: "transparent"; border.width: 2; border.color: Theme.accent; visible: parent.checked }
                onClicked: {
                    row.pop.changed(App.props.setFolderIcon(row.pop.one.path, modelData[0]));
                    if (row.pop.owner)
                        row.pop.owner.pane.model.reload();
                }
            }
        }
    }
}
