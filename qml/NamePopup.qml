import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// Asks for a name (New folder, New file, Rename) over the dialog. `ask` takes the heading, the
// button text, the starting name and a function that tries the name and returns "" when done or
// a sentence saying why not, which then shows under the field.
Popup {
    id: pop
    property string heading
    property string okText
    property var tryName: null
    property string problem

    function ask(title, ok, initial, tryFn) {
        heading = title;
        okText = ok;
        tryName = tryFn;
        problem = "";
        field.text = initial;
        open();
        field.forceActiveFocus();
        const dot = initial.lastIndexOf(".");
        field.select(0, dot > 0 ? dot : initial.length);
    }
    function confirm() {
        problem = tryName(field.text.trim());
        if (problem === "")
            close();
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(420, parent.width - 40)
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
        Field {
            id: field
            Layout.fillWidth: true
            Accessible.name: pop.heading
            Keys.onReturnPressed: pop.confirm()
            Keys.onEnterPressed: pop.confirm()
            onTextEdited: pop.problem = ""
        }
        RowLayout {
            Layout.fillWidth: true
            visible: pop.problem !== ""
            Txt {
                Layout.fillWidth: true
                text: pop.problem
                color: Theme.error
                wrapMode: Text.WordWrap
                small: true
            }
            UqCopy {
                objectName: "problemCopy"
                copyText: pop.problem
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; onClicked: pop.close() }
            Btn { text: pop.okText; primary: true; onClicked: pop.confirm() }
        }
    }
}
