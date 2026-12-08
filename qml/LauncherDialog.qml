import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import UqPortal

// An app (a browser's "Install as app", for example) asks to add a launcher to the app list:
// its icon, its name (changeable unless the app says not) and, for a web app, the address.
// Add or Cancel. The answer is ctl.accept([name]).
Window {
    id: win
    required property QtObject ctl
    readonly property var req: ctl.req

    title: req.webapp ? "Install this web app?" : "Add to your apps?"
    width: 440
    height: Math.max(240, column.implicitHeight + 2 * Theme.gapOut)
    minimumWidth: 360
    minimumHeight: 220
    color: Theme.bg
    flags: Qt.Dialog
    modality: req.modal === false ? Qt.NonModal : Qt.ApplicationModal

    palette.window: Theme.bg
    palette.base: Theme.surface
    palette.text: Theme.text
    palette.windowText: Theme.text
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.accentText

    function add() {
        if (name.text.trim() !== "" || !req.editableName)
            ctl.accept([name.text]);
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
            font.pointSize: Theme.headingSize * 0.8
            font.weight: Font.DemiBold
        }
        Txt {
            Layout.fillWidth: true
            visible: !!win.req.appName
            text: (win.req.appName || "") + " wants to add it to your app list."
            wrapMode: Text.Wrap
            muted: true
        }
        RowLayout {
            spacing: Theme.gap + 4
            Layout.fillWidth: true
            Image {
                source: win.req.icon || "image://icon/application-x-executable"
                sourceSize: Qt.size(64, 64)
                fillMode: Image.PreserveAspectFit
                Layout.preferredWidth: 64
                Layout.preferredHeight: 64
                Accessible.name: "Icon"
            }
            ColumnLayout {
                spacing: Theme.gapIn
                Layout.fillWidth: true
                Field {
                    id: name
                    Layout.fillWidth: true
                    text: win.req.name
                    readOnly: !win.req.editableName
                    Accessible.name: "Name"
                    focus: true
                    Keys.onReturnPressed: win.add()
                    Keys.onEnterPressed: win.add()
                }
                Txt {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: win.req.target
                    muted: true
                    small: true
                }
            }
        }
        Item { Layout.fillHeight: true }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; onClicked: win.ctl.cancel() }
            Btn {
                primary: true
                text: win.req.webapp ? "Install" : "Add"
                enabled: name.text.trim() !== "" || !win.req.editableName
                onClicked: win.add()
            }
        }
    }
}
