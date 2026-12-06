import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// Format: erases a drive and makes a new, empty one of the kind picked, with a name.
// exFAT is picked first (it works everywhere); a kind this computer has no tools for says which
// package adds them. Formatting can't be taken back, so Cancel has the keyboard and the button
// says what it does.
Popup {
    id: pop
    property var drive: ({})
    property string type: "exfat"
    property string problem
    readonly property var drives: App.drives
    readonly property var picked: (drives.formats.find(f => f.type === pop.type)) || {}
    /// Just before the drive is erased: the window leaves it if it is in it.
    signal formatting(var drive)

    function ask(place) {
        drive = place;
        type = "exfat";
        name.text = (place.name || "").indexOf(" drive") > 0 ? "" : place.name;
        problem = "";
        open();
        cancel.forceActiveFocus();
    }
    function confirm() {
        problem = drives.labelProblem(type, name.text.trim());
        if (problem !== "" || picked.available === false)
            return;
        close();
        formatting(drive);
        drives.format(drive.id, type, name.text.trim());
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(520, parent.width - 40)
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
        Txt {
            Layout.fillWidth: true
            text: "Format “" + (pop.drive.name || "") + "”"
            font.weight: Font.DemiBold
            elide: Text.ElideMiddle
        }
        Txt {
            Layout.fillWidth: true
            text: "Everything on this drive (" + (pop.drive.detail || "") + ") will be erased. This can't be undone."
            wrapMode: Text.WordWrap
            color: Theme.error
            small: true
        }
        Repeater {
            model: pop.drives.formats
            delegate: ItemDelegate {
                id: opt
                required property var modelData
                Layout.fillWidth: true
                implicitHeight: 52
                hoverEnabled: true
                enabled: modelData.available !== false
                objectName: "format-" + modelData.type
                Accessible.name: modelData.name
                Accessible.description: modelData.detail
                background: UqPick {
                    id: optPick
                    selected: pop.type === opt.modelData.type
                    hovered: opt.hovered
                    focused: opt.visualFocus
                    usable: opt.enabled
                }
                contentItem: ColumnLayout {
                    spacing: 2
                    opacity: opt.enabled ? 1 : 0.5
                    Txt { text: opt.modelData.name; color: optPick.ink; font.weight: Font.DemiBold }
                    Txt {
                        Layout.fillWidth: true
                        text: opt.modelData.available === false ? "Needs the " + opt.modelData.needs + " package." : opt.modelData.detail
                        color: optPick.ink
                        opacity: 0.8
                        small: true
                        elide: Text.ElideRight
                    }
                }
                onClicked: { pop.type = modelData.type; pop.problem = ""; }
            }
        }
        Txt { text: "Name"; small: true; muted: true; Layout.topMargin: Theme.gapIn }
        Field {
            id: name
            Layout.fillWidth: true
            Accessible.name: "Name"
            placeholderText: "No name"
            onTextEdited: pop.problem = ""
        }
        Txt {
            Layout.fillWidth: true
            visible: pop.problem !== ""
            text: pop.problem
            color: Theme.error
            wrapMode: Text.WordWrap
            small: true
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
                objectName: "formatGo"
                text: "Erase and format"
                enabled: pop.picked.available !== false
                onClicked: pop.confirm()
            }
        }
    }
}
