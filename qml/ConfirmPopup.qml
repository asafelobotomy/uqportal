import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// Asks before something that can't be taken back (deleting from the trash). `ask` takes the
// heading, a sentence saying what will happen, the button's text and what to do on yes. Cancel
// has the keyboard, so Enter alone never deletes.
Popup {
    id: pop
    property string heading
    property string detail
    property string okText
    property var then: null

    function ask(title, text, ok, fn) {
        heading = title;
        detail = text;
        okText = ok;
        then = fn;
        open();
        cancel.forceActiveFocus();
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(440, parent.width - 40)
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
        Txt { text: pop.heading; font.weight: Font.DemiBold }
        Txt {
            Layout.fillWidth: true
            text: pop.detail
            wrapMode: Text.WordWrap
            muted: true
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.gap
            spacing: Theme.gap
            Item { Layout.fillWidth: true }
            Btn {
                id: cancel
                text: "Cancel"
                onClicked: pop.close()
                Keys.onReturnPressed: pop.close()
                Keys.onEnterPressed: pop.close()
            }
            Btn {
                text: pop.okText
                Accessible.name: pop.okText
                onClicked: {
                    pop.close();
                    pop.then();
                }
            }
        }
    }
}
