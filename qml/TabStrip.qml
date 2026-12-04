import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// The file manager's tabs, shown once there are two: a click shows a tab, its ✕ or a middle click
// closes it. Ctrl+T opens one, Ctrl+W closes, Ctrl+Tab steps.
Rectangle {
    id: strip
    property var titles: []
    property int current: 0
    signal picked(int index)
    signal closed(int index)

    implicitHeight: 38
    color: Theme.surface

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.gapOut
        anchors.rightMargin: Theme.gapOut
        anchors.bottomMargin: 4
        spacing: 4

        Repeater {
            model: strip.titles
            AbstractButton {
                id: tab
                required property int index
                required property string modelData
                readonly property bool shown: index === strip.current
                Layout.fillWidth: true
                Layout.maximumWidth: 240
                Layout.fillHeight: true
                hoverEnabled: true
                Accessible.role: Accessible.PageTab
                Accessible.name: modelData
                onClicked: strip.picked(index)
                background: UqPick {
                    id: pick
                    selected: tab.shown
                    hovered: tab.hovered
                }
                contentItem: RowLayout {
                    spacing: 6
                    Image {
                        Layout.leftMargin: 8
                        source: "image://icon/folder"
                        sourceSize: Qt.size(16, 16)
                    }
                    Txt {
                        Layout.fillWidth: true
                        text: tab.modelData
                        color: pick.ink
                        elide: Text.ElideMiddle
                        font.weight: tab.shown ? Font.DemiBold : Font.Normal
                    }
                    Btn {
                        implicitHeight: 24
                        iconName: "window-close"
                        ToolTip.text: "Close tab (Ctrl+W)"
                        onClicked: strip.closed(tab.index)
                    }
                }
                TapHandler {
                    acceptedButtons: Qt.MiddleButton
                    onTapped: strip.closed(tab.index)
                }
            }
        }
        Item { Layout.fillWidth: true }
    }
}
