import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// Properties of what is selected (Alt+Enter, or the right-click menu): what it is, how big,
// where, when it changed and whether you can change it. A folder's size is counted in the
// background and shows when it is known; closing stops the count. `show` takes the list's rows.
Popup {
    id: pop
    property var items: []
    readonly property var one: items.length === 1 ? items[0] : null
    /// Moved on after a change here, so the lines are read again.
    property int asked: 0
    readonly property var info: asked, one ? App.props.info(one.path) : ({})
    property string problem
    readonly property var total: App.props.total

    function show(rows) {
        if (rows.length === 0)
            return;
        items = rows;
        problem = "";
        App.props.measure(rows.map(r => r.path));
        open();
        closeBtn.forceActiveFocus();
    }
    onClosed: App.props.stop()

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(460, parent.width - 40)
    modal: true
    focus: true
    padding: Theme.gapOut
    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.color: Qt.alpha(Theme.border, 0.7)
    }
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.bg, 0.5) }

    component Line: RowLayout {
        property string label
        property string value
        Layout.fillWidth: true
        visible: value !== ""
        spacing: Theme.gap
        Txt {
            Layout.preferredWidth: 92
            Layout.alignment: Qt.AlignTop
            text: parent.label
            muted: true
        }
        Txt {
            Layout.fillWidth: true
            text: parent.value
            wrapMode: Text.WrapAnywhere
            Accessible.name: parent.label + ": " + parent.value
        }
    }

    contentItem: ColumnLayout {
        spacing: Theme.gap
        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: Theme.gap
            spacing: Theme.gapOut
            Image {
                source: "image://icon/" + (pop.one ? pop.one.icon : "document-multiple")
                sourceSize: Qt.size(48, 48)
                Layout.preferredWidth: 48
                Layout.preferredHeight: 48
            }
            Txt {
                Layout.fillWidth: true
                text: pop.one ? pop.one.name : pop.items.length + " items"
                font.pointSize: Theme.headingSize * 0.8
                font.weight: Font.DemiBold
                wrapMode: Text.WrapAnywhere
                maximumLineCount: 3
                elide: Text.ElideRight
            }
        }
        Line { label: "Type"; value: pop.one ? (pop.info.type || "") + (pop.info.isLink ? " (link)" : "") : "" }
        Line { label: "Size"; value: Logic.totalText(pop.total, !!pop.one && !pop.one.isDir) }
        Line { label: "Where"; value: pop.one && !pop.one.where ? pop.info.folder || "" : "" }
        Line { label: "Was in"; value: pop.one && pop.one.where ? pop.one.where : "" }
        Line { label: "Points to"; value: pop.info.linkTarget || "" }
        Line { label: "Changed"; value: pop.info.modified ? Logic.formatFullDate(pop.info.modified) : "" }
        Line { label: "Made"; value: pop.info.created ? Logic.formatFullDate(pop.info.created) : "" }
        Line { label: "Owner"; value: pop.info.owner || "" }
        Line { label: "Access"; value: (pop.info.access || "") + (pop.info.executable && !pop.info.canRun ? ". It can be run as a program" : "") }
        CheckBox {
            visible: !!pop.info.canRun && !(pop.one && pop.one.where)
            text: "Can run as a program"
            checked: !!pop.info.executable
            font.family: Theme.fontUi
            palette.windowText: Theme.text
            onToggled: {
                pop.problem = App.props.setExecutable(pop.one.path, checked);
                pop.asked++;
            }
        }
        Txt {
            Layout.fillWidth: true
            visible: pop.problem !== ""
            text: pop.problem
            color: Theme.error
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.gap
            Item { Layout.fillWidth: true }
            Btn {
                id: closeBtn
                text: "Close"
                onClicked: pop.close()
                Keys.onReturnPressed: pop.close()
                Keys.onEnterPressed: pop.close()
            }
        }
    }
}
