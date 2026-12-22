import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import UqPortal
import "logic.js" as Logic

// A permission question (the camera, the location, a screenshot without asking): the app's
// title, subtitle and body, its choices, and the deny and grant buttons. Deny holds the
// keyboard, so Enter never grants by accident; Esc and the close button deny too. The answer is
// ctl.accept([choices]) or ctl.cancel().
Window {
    id: win
    required property QtObject ctl
    readonly property var req: ctl.req
    property var choiceValues: ({})

    title: req.title !== "" ? req.title : "Allow access?"
    width: 440
    height: Math.max(220, column.implicitHeight + 2 * Theme.gapOut)
    minimumWidth: 360
    minimumHeight: 200
    color: Theme.bg
    flags: Qt.Dialog
    modality: req.modal === false ? Qt.NonModal : Qt.ApplicationModal

    palette.window: Theme.bg
    palette.base: Theme.surface
    palette.text: Theme.text
    palette.windowText: Theme.text
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.accentText

    function grant() {
        ctl.accept([Logic.choiceAnswers(req.choices, choiceValues)]);
    }

    Shortcut { sequences: [StandardKey.Cancel]; onActivated: win.ctl.cancel() }

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: Theme.gapOut
        spacing: Theme.gap

        RowLayout {
            spacing: Theme.gap + 4
            Layout.fillWidth: true
            Image {
                source: "image://icon/" + (win.req.icon || win.req.appIcon || "dialog-question")
                sourceSize: Qt.size(40, 40)
                Layout.preferredWidth: 40
                Layout.preferredHeight: 40
                Layout.alignment: Qt.AlignTop
            }
            ColumnLayout {
                spacing: 2
                Layout.fillWidth: true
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
                    text: win.req.subtitle
                    wrapMode: Text.Wrap
                }
                Txt {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: win.req.body
                    wrapMode: Text.Wrap
                    muted: true
                    small: true
                }
            }
        }
        Repeater {
            model: win.req.choices
            delegate: Loader {
                required property var modelData
                Layout.fillWidth: true
                sourceComponent: modelData.options.length === 0 ? checkChoice : comboChoice
                Component {
                    id: checkChoice
                    CheckBox {
                        // "<" + U+2060: this control would take text that looks like HTML as HTML.
                        text: modelData.label.replace(/</g, "<\u2060")
                        checked: modelData.initial === "true"
                        font.family: Theme.fontUi
                        onToggled: win.choiceValues[modelData.id] = checked ? "true" : "false"
                    }
                }
                Component {
                    id: comboChoice
                    RowLayout {
                        spacing: Theme.gap
                        Txt { text: modelData.label }
                        UqCombo {
                            Layout.fillWidth: true
                            model: modelData.options.map(o => o.label)
                            currentIndex: Math.max(0, modelData.options.findIndex(o => o.id === modelData.initial))
                            font.family: Theme.fontUi
                            onActivated: i => win.choiceValues[modelData.id] = modelData.options[i].id
                        }
                    }
                }
            }
        }
        Item { Layout.fillHeight: true }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap
            Item { Layout.fillWidth: true }
            Btn {
                id: deny
                text: win.req.denyLabel
                focus: true
                onClicked: win.ctl.cancel()
                Keys.onReturnPressed: win.ctl.cancel()
                Keys.onEnterPressed: win.ctl.cancel()
            }
            Btn {
                primary: true
                text: win.req.grantLabel
                onClicked: win.grant()
                Keys.onReturnPressed: win.grant()
                Keys.onEnterPressed: win.grant()
            }
        }
    }
}
