import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// The file manager's tabs, shown once there are two: a click shows a tab, its ✕ or a middle click
// closes it, + opens one more, a right-click (or Menu, Shift+F10) opens its menu (TabSession.qml). Ctrl+T opens one, Ctrl+W closes, Ctrl+Tab steps, Ctrl+Shift+PgUp
// and PgDown move the tab. Files let go over a tab go into its folder.
Rectangle {
    id: strip
    property var titles: []
    property var icons: []
    property int current: 0
    signal picked(int index)
    signal closed(int index)
    signal added()
    signal menuAsked(int index)
    signal dropped(int index, var urls, bool copy, bool link)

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
                Keys.onPressed: ev => {
                    if (ev.key === Qt.Key_Menu || (ev.key === Qt.Key_F10 && (ev.modifiers & Qt.ShiftModifier))) {
                        strip.menuAsked(index);
                        ev.accepted = true;
                    }
                }
                background: UqPick {
                    id: pick
                    selected: tab.shown
                    hovered: tab.hovered
                }
                contentItem: RowLayout {
                    spacing: 6
                    Image {
                        Layout.leftMargin: 8
                        source: "image://icon/" + (strip.icons[tab.index] || "folder")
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
// uq-nav: Ctrl+W closes the tab (Manager Shortcuts)
                TapHandler {
                    acceptedButtons: Qt.MiddleButton
                    onTapped: strip.closed(tab.index)
                }
// uq-nav: Menu or Shift+F10 on a tab opens the same menu (Keys.onPressed above)
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: strip.menuAsked(tab.index)
                }
                DropArea {
                    id: dropHere
                    anchors.fill: parent
                    keys: ["text/uri-list"]
                    onDropped: drop => {
                        strip.dropped(tab.index, drop.urls.map(u => u.toString()), drop.proposedAction === Qt.CopyAction, drop.proposedAction === Qt.LinkAction);
                        drop.acceptProposedAction();
                    }
                    // A drag that rests on a tab shows it, so the files can go on into a folder there.
                    Timer { interval: 700; running: dropHere.containsDrag && !tab.shown; onTriggered: strip.picked(tab.index) }
                }
                UqPick {
                    anchors.fill: parent
                    visible: dropHere.containsDrag && !tab.shown
                    hovered: true
                }
            }
        }
        Btn {
            Layout.alignment: Qt.AlignVCenter
            implicitHeight: 28
            iconName: "tab-new"
            ToolTip.text: "New tab (Ctrl+T)"
            Accessible.name: "New tab"
            onClicked: strip.added()
        }
        Item { Layout.fillWidth: true }
    }
}
