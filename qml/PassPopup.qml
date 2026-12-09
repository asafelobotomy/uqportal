import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// Asks for the passphrase of an encrypted drive, or the password of an archive.
// `ask(name, then)` calls `then(passphrase)` when it is confirmed; a drive's is handed to the
// disk service and kept nowhere. `askArchive(name, wrong, then, otherwise)` also calls
// `otherwise()` when it is closed without one.
Popup {
    id: pop
    property string driveName
    property var then: null
    property var otherwise: null
    property bool bitlocker: false
    property bool archive: false
    property bool wrong: false
    property bool answered: false

    function ask(name, thenFn, isBitlocker) {
        show(name, thenFn, null);
        bitlocker = !!isBitlocker;
        archive = false;
    }
    function askArchive(name, wasWrong, thenFn, otherwiseFn) {
        show(name, thenFn, otherwiseFn);
        bitlocker = false;
        archive = true;
        wrong = wasWrong;
    }
    function show(name, thenFn, otherwiseFn) {
        driveName = name;
        then = thenFn;
        otherwise = otherwiseFn;
        answered = false;
        field.text = "";
        open();
        field.forceActiveFocus();
    }
    function confirm() {
        if (field.text === "")
            return;
        const p = field.text;
        field.text = "";
        answered = true;
        close();
        then(p);
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(420, parent.width - 40)
    modal: true
    focus: true
    padding: Theme.gapOut
    onClosed: {
        field.text = "";
        if (!answered && otherwise)
            otherwise();
    }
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
            text: pop.archive ? (pop.wrong ? "That password didn't open it. Try again." : "This archive is locked with a password. Enter it to open what is inside.")
                : pop.bitlocker ? "This drive is locked with Windows BitLocker. Enter its password, or its 48-digit recovery key."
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
