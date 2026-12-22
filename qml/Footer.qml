import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// The dialog's bottom: the name to save as, what went wrong (or "Replace?"), New folder, the
// app's choices and file type filter, and Cancel / the main button.
Rectangle {
    id: foot
    required property var dialog
    readonly property alias name: nameField.text

    implicitHeight: col.implicitHeight + 2 * Theme.gapOut
    color: Theme.surface

    function setName(n) {
        nameField.text = n;
        dialog.replacing = "";
    }
    function focusName() {
        nameField.forceActiveFocus();
        const dot = nameField.text.lastIndexOf(".");
        nameField.select(0, dot > 0 ? dot : nameField.text.length);
    }

    ColumnLayout {
        id: col
        anchors.fill: parent
        anchors.margins: Theme.gapOut
        spacing: Theme.gap

        RowLayout {
            Layout.fillWidth: true
            visible: foot.dialog.saving
            spacing: Theme.gap
            Txt { text: "Name" }
            Field {
                id: nameField
                Layout.fillWidth: true
                Accessible.name: "File name"
                onTextEdited: foot.dialog.replacing = ""
                Keys.onReturnPressed: foot.dialog.accept()
                Keys.onEnterPressed: foot.dialog.accept()
            }
        }
        Rectangle {
            Layout.fillWidth: true
            visible: foot.dialog.problem !== "" || foot.dialog.replacing !== ""
            implicitHeight: msgRow.implicitHeight + 12
            radius: Theme.radiusControl
            color: Qt.alpha(foot.dialog.replacing !== "" ? Theme.warning : Theme.error, 0.16)
            RowLayout {
                id: msgRow
                anchors.fill: parent
                anchors.margins: 6
                anchors.leftMargin: 10
                Txt {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    text: foot.dialog.problem !== "" ? foot.dialog.problem
                        : foot.dialog.saving ? "“" + nameField.text.trim() + "” is already here. Replace it?"
                        : "Some of these files are already in this folder. Replace them?"
                }
                UqCopy {
                    objectName: "problemCopy"
                    copyText: foot.dialog.problem
                }
                Btn {
                    visible: foot.dialog.replacing !== "" && foot.dialog.problem === ""
                    text: "Replace"
                    onClicked: foot.dialog.accept()
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap
            Btn {
                visible: foot.dialog.saving || foot.dialog.pickFolder
                iconName: "folder-new"
                text: "New folder"
                ToolTip.text: "Ctrl+Shift+N"
                onClicked: foot.dialog.actions.newFolder(true)
            }
            Repeater {
                model: foot.dialog.req.choices
                delegate: Loader {
                    required property var modelData
                    sourceComponent: modelData.options.length === 0 ? checkChoice : comboChoice
                    Component {
                        id: checkChoice
                        CheckBox {
                            // "<" + U+2060: this control would take text that looks like HTML as HTML.
                            text: modelData.label.replace(/</g, "<\u2060")
                            checked: modelData.initial === "true"
                            font.family: Theme.fontUi
                            onToggled: foot.dialog.choiceValues[modelData.id] = checked ? "true" : "false"
                        }
                    }
                    Component {
                        id: comboChoice
                        RowLayout {
                            Txt { text: modelData.label }
                            UqCombo {
                                model: modelData.options.map(o => o.label)
                                currentIndex: Math.max(0, modelData.options.findIndex(o => o.id === modelData.initial))
                                onActivated: i => foot.dialog.choiceValues[modelData.id] = modelData.options[i].id
                            }
                        }
                    }
                }
            }
            Item { Layout.fillWidth: true }
            UqCombo {
                id: filterBox
                visible: foot.dialog.req.filters.length > 0
                Layout.preferredWidth: 220
                model: foot.dialog.req.filters.map(f => f.name)
                currentIndex: foot.dialog.filterIndex
                Accessible.name: "File type"
                font.family: Theme.fontUi
                onActivated: i => {
                    foot.dialog.filterIndex = i;
                    if (foot.dialog.saving)
                        nameField.text = Logic.nameForFilter(nameField.text, foot.dialog.req.filters[i].globs);
                }
            }
            Btn {
                text: "Cancel"
                onClicked: foot.dialog.ctl.cancel()
            }
            Btn {
                id: acceptBtn
                primary: true
                text: Logic.acceptLabel(foot.dialog.req)
                onClicked: foot.dialog.accept()
            }
        }
    }
}
