import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// A menu entry in the theme: a tick when checked, the text, and its key on the right.
MenuItem {
    id: item
    property string keys

    implicitWidth: 260
    implicitHeight: 32
    leftPadding: 10
    rightPadding: 12
    indicator: null
    arrow: null
    background: Rectangle {
        radius: Theme.radiusControl
        color: item.highlighted ? Theme.selection : "transparent"
    }
    contentItem: RowLayout {
        spacing: 8
        opacity: item.enabled ? 1 : 0.45
        Txt {
            Layout.preferredWidth: 14
            text: item.checkable && item.checked ? "✓" : ""
            color: Theme.accent
        }
        Txt { Layout.fillWidth: true; text: item.text }
        Txt { text: item.keys; muted: true; small: true }
    }
}
