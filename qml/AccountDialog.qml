import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import UqPortal

// An app asks who the user is: the picture and the name it would get, the app's reason, and
// Share or Cancel. The name can be changed first and the picture left out. The answer is
// ctl.accept([name, withPicture]).
Window {
    id: win
    required property QtObject ctl
    readonly property var req: ctl.req

    title: req.appName ? "Share your details with " + req.appName + "?" : "Share your details?"
    width: 440
    height: Math.max(260, column.implicitHeight + 2 * Theme.gapOut)
    minimumWidth: 360
    minimumHeight: 240
    color: Theme.bg
    flags: Qt.Dialog
    modality: Qt.ApplicationModal

    palette.window: Theme.bg
    palette.base: Theme.surface
    palette.text: Theme.text
    palette.windowText: Theme.text
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.accentText

    function share() {
        ctl.accept([name.text, picture.visible && picture.checked]);
    }

    Shortcut { sequences: [StandardKey.Cancel]; onActivated: win.ctl.cancel() }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: Theme.gapOut
        spacing: Theme.gap

        Txt {
            Layout.fillWidth: true
            text: win.title
            wrapMode: Text.Wrap
            font.pointSize: Theme.headingSize * 0.8
            font.weight: Font.DemiBold
        }
        Txt {
            Layout.fillWidth: true
            visible: text !== ""
            text: win.req.reason
            wrapMode: Text.Wrap
            muted: true
        }
        RowLayout {
            spacing: Theme.gap + 4
            Layout.fillWidth: true
            Image {
                source: win.req.image && picture.checked ? win.req.image : "image://icon/avatar-default"
                sourceSize: Qt.size(64, 64)
                fillMode: Image.PreserveAspectCrop
                Layout.preferredWidth: 64
                Layout.preferredHeight: 64
            }
            ColumnLayout {
                spacing: Theme.gapIn
                Layout.fillWidth: true
                Field {
                    id: name
                    Layout.fillWidth: true
                    text: win.req.name
                    placeholderText: win.req.name
                    Accessible.name: "Name"
                    focus: true
                    Keys.onReturnPressed: win.share()
                    Keys.onEnterPressed: win.share()
                }
                Txt {
                    Layout.fillWidth: true
                    text: "User name: " + win.req.id
                    muted: true
                    small: true
                }
            }
        }
        CheckBox {
            id: picture
            visible: !!win.req.image
            checked: true
            text: "Share my picture"
            font.family: Theme.fontUi
        }
        Item { Layout.fillHeight: true }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; onClicked: win.ctl.cancel() }
            Btn {
                primary: true
                text: "Share"
                onClicked: win.share()
            }
        }
    }
}
