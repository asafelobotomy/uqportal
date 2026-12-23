import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// The Network window: an address to connect to (`askAddress`), with what the network announces
// and the folders connected before to pick from (NetPlaces.qml); then
// whatever the other computer asks through App.network.question: a password (with a name and a
// domain when it wants them, and "remember" when the keyring can keep it), or a choice such as
// "this computer is new, log in anyway?". Closing it any other way cancels the connection.
Popup {
    id: pop
    /// "address", "password" or "choice".
    property string kind: "address"
    property var q: ({})
    property var then: null
    property bool answered: false

    function askAddress(thenFn) {
        kind = "address";
        then = thenFn;
        answered = false;
        address.text = "";
        App.network.lookNearby();
        open();
        address.forceActiveFocus();
    }
    /// Shows App.network's question.
    function ask(question) {
        q = question;
        kind = question.kind;
        answered = false;
        user.text = question.user || "";
        domain.text = question.domain || "";
        password.text = "";
        save.checked = false;
        open();
        if (kind === "password")
            (question.needUser && user.text === "" ? user : password).forceActiveFocus();
    }
    function confirm() {
        answered = true;
        if (kind === "address") {
            const a = address.text.trim();
            close();
            if (a !== "")
                then(a);
            return;
        }
        const with_ = { password: password.text, user: user.text, domain: domain.text, save: save.checked };
        password.text = "";
        close();
        App.network.answer(with_);
    }
    function choose(i) {
        answered = true;
        close();
        App.network.answer({ choice: i });
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(460, parent.width - 40)
    modal: true
    focus: true
    padding: Theme.gapOut
    onClosed: {
        password.text = "";
        if (!answered && kind !== "address")
            App.network.answer({});
    }
    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.color: Qt.alpha(Theme.border, 0.7)
    }
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.bg, 0.5) }

    component Line: Field {
        Layout.fillWidth: true
        Keys.onReturnPressed: pop.confirm()
        Keys.onEnterPressed: pop.confirm()
    }

    contentItem: ColumnLayout {
        spacing: Theme.gap
        Txt {
            Layout.fillWidth: true
            text: pop.kind === "address" ? "Network" : pop.kind === "password" ? "Password needed" : "Before connecting"
            font.weight: Font.DemiBold
        }
        Txt {
            Layout.fillWidth: true
            visible: pop.kind !== "address"
            text: pop.q.message || ""
            wrapMode: Text.Wrap
            muted: true
            small: true
        }
        Line {
            id: address
            visible: pop.kind === "address"
            placeholderText: "sftp://name@computer/folder, smb://computer/share, ftp://, davs://, nfs://"
            Accessible.name: "Network address"
        }
        Txt {
            visible: pop.kind === "address"
            Layout.fillWidth: true
            text: "sftp is for computers you reach with SSH, smb for Windows and NAS shares, ftp for file servers, dav and davs for WebDAV (Nextcloud), nfs for Unix shares. A phone plugged in by USB shows up in the side list by itself."
            wrapMode: Text.Wrap
            muted: true
            small: true
        }
        NetPlaces {
            visible: pop.kind === "address"
            Layout.fillWidth: true
            onPicked: a => { address.text = a; pop.confirm(); }
        }
        Line { id: user; visible: pop.kind === "password" && !!pop.q.needUser; placeholderText: "Name"; Accessible.name: "User name" }
        Line { id: domain; visible: pop.kind === "password" && !!pop.q.needDomain; placeholderText: "Domain"; Accessible.name: "Domain" }
        Line { id: password; visible: pop.kind === "password"; echoMode: TextInput.Password; placeholderText: "Password"; Accessible.name: "Password" }
        CheckBox {
            id: save
            visible: pop.kind === "password" && !!pop.q.canSave
            text: "Remember it in the keyring"
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap
            Item { Layout.fillWidth: true }
            Btn { visible: pop.kind !== "choice"; text: "Cancel"; onClicked: pop.close() }
            Btn {
                visible: pop.kind !== "choice"
                text: "Connect"
                primary: true
                enabled: pop.kind === "address" ? address.text.trim() !== "" : true
                onClicked: pop.confirm()
            }
            // The other computer's own choices, in its order; none is the default on Enter.
            Repeater {
                model: pop.kind === "choice" ? pop.q.choices : []
                Btn {
                    required property string modelData
                    required property int index
                    text: modelData
                    onClicked: pop.choose(index)
                }
            }
        }
    }
}
