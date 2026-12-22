import QtQuick
import QtQuick.Controls

// A text button in the theme: filled with the accent when `primary`, else a quiet surface. An
// `icon` (a theme icon name) goes before the text, or alone when there is no text.
AbstractButton {
    id: btn
    property bool primary: false
    property string iconName

    implicitHeight: 34
    implicitWidth: text === "" ? implicitHeight : row.implicitWidth + 26
    hoverEnabled: true
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : 0.45
    Accessible.name: text !== "" ? text : (ToolTip.text || iconName)
    ToolTip.delay: 600
    ToolTip.visible: hovered && ToolTip.text !== ""

    readonly property color fg: primary ? Theme.accentText : Theme.text

    background: Rectangle {
        radius: Theme.radiusControl
        color: btn.primary ? Theme.accent : (btn.text === "" && !btn.checked ? "transparent" : Theme.surfaceAlt)
        border.color: btn.visualFocus ? Theme.accent : (btn.primary || btn.text === "" ? "transparent" : Qt.alpha(Theme.border, 0.7))
        border.width: btn.visualFocus ? 2 : 1
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: btn.fg
            opacity: btn.down ? 0.18 : btn.hovered ? 0.08 : 0
            Behavior on opacity { NumberAnimation { duration: Theme.motionFast } }
        }
    }
    contentItem: Item {
        implicitWidth: row.implicitWidth
        Row {
            id: row
            anchors.centerIn: parent
            spacing: 6
            Image {
                visible: btn.iconName !== ""
                anchors.verticalCenter: parent.verticalCenter
                source: btn.iconName ? "image://icon/" + btn.iconName : ""
                sourceSize: Qt.size(18, 18)
                width: 18
                height: 18
            }
            Text {
                visible: btn.text !== ""
                anchors.verticalCenter: parent.verticalCenter
                textFormat: Text.PlainText
                text: btn.text
                color: btn.fg
                font.family: Theme.fontUi
                font.pointSize: Theme.bodySize
                font.weight: btn.primary ? Font.DemiBold : Font.Normal
            }
        }
    }
}
