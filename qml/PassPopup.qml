import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// Asks for the passphrase of an encrypted drive. `ask(name, then)` calls `then(passphrase)`
// when it is confirmed. The passphrase is handed to the disk service and kept nowhere.
Popup {
    id: pop
    property string driveName
    property var then: null
    property bool bitlocker: false

    function ask(name, thenFn, isBitlocker) {
        driveName = name;
        bitlocker = !!isBitlocker;
        then = thenFn;
        field.text = "";
        open();
        field.forceActiveFocus();
    }
    function confirm() {
        if (field.text === "")
            return;
        const p = field.text;
        field.text = "";
        close();
        then(p);
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(420, parent.width - 40)
    modal: true
    focus: true
    padding: Theme.gapOut
    onClosed: field.text = ""
    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.color: Qt.alpha(Theme.border, 0.7)
    }
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.bg, 0.5) }

    contentItem: ColumnLayout {
        spacing: Theme.gap
        Txt {
            Layout.fillWidth: true
            text: "Unlock “" + pop.driveName + "”"
            font.weight: Font.DemiBold
            elide: Text.ElideMiddle
        }
        Txt {
            Layout.fillWidth: true
            text: pop.bitlocker ? "This drive is locked with Windows BitLocker. Enter its password, or its 48-digit recovery key."
                                : "This drive is encrypted. Enter its passphrase."
            wrapMode: Text.WordWrap
            muted: true
            small: true
        }
        Field {
            id: field
            Layout.fillWidth: true
            echoMode: TextInput.Password
            Accessible.name: "Passphrase"
            Keys.onReturnPressed: pop.confirm()
            Keys.onEnterPressed: pop.confirm()
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; onClicked: pop.close() }
            Btn { text: "Unlock"; primary: true; enabled: field.text !== ""; onClicked: pop.confirm() }
        }
    }
}
