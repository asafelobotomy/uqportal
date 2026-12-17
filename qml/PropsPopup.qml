import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// Properties of what is selected (Alt+Enter, or the right-click menu): what it is, how big,
// where, when it changed, which app opens it; for one item also who may read and change it
// (Access) and, for a file, its checksums. A folder's size is counted in the background and
// shows when it is known; closing stops the counts. `show` takes the list's rows.
Popup {
    id: pop
    property var items: []
    readonly property var one: items.length === 1 ? items[0] : null
    /// Moved on after a change here, so the lines are read again.
    property int asked: 0
    readonly property var info: asked, one ? App.props.info(one.path) : ({})
    property string problem
    /// The page on show: 0 General, 1 Access, 2 Checksums.
    property int page: 0
    readonly property var pages: !one || one.where ? ["General"] : one.isDir ? ["General", "Access"] : ["General", "Access", "Checksums"]
    /// The apps that open it, the default first (one file only).
    readonly property var apps: asked, one && !one.isDir && !one.where && info.mime ? App.opener.appsFor(info.mime) : []
    function changed(why) {
        problem = why;
        asked++;
    }
    readonly property var total: App.props.total

    function show(rows) {
        if (rows.length === 0)
            return;
        items = rows;
        problem = "";
        page = 0;
        App.props.measure(rows.map(r => r.path));
        open();
        closeBtn.forceActiveFocus();
    }
    onClosed: App.props.stop()

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(pop.page === 2 ? 560 : 460, parent.width - 40)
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
        // Alt+1, Alt+2, Alt+3 open the pages, wherever the keyboard is in the window.
        Keys.onPressed: event => {
            const i = event.key - Qt.Key_1;
            if ((event.modifiers & Qt.AltModifier) && i >= 0 && i < pop.pages.length) {
                pop.page = i;
                event.accepted = true;
            }
        }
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
        Row {
            visible: pop.pages.length > 1
            Layout.bottomMargin: Theme.gap
            spacing: Theme.gap
            Repeater {
                model: pop.pages
                delegate: Btn {
                    required property string modelData
                    required property int index
                    text: modelData
                    primary: pop.page === index
                    ToolTip.text: "Alt+" + (index + 1)
                    onClicked: pop.page = index
                }
            }
        }
        ColumnLayout {
            visible: pop.page === 0
            Layout.fillWidth: true
            spacing: Theme.gap
        Line { label: "Type"; value: pop.one ? (pop.info.type || "") + (pop.info.isLink ? " (link)" : "") : "" }
        Line { label: "Size"; value: Logic.totalText(pop.total, !!pop.one && !pop.one.isDir) }
        Line { label: "Where"; value: pop.one && !pop.one.where ? pop.info.folder || "" : "" }
        Line { label: "Was in"; value: pop.one && pop.one.where ? pop.one.where : "" }
        Line { label: "Points to"; value: pop.info.linkTarget || "" }
        Line { label: "Changed"; value: pop.info.modified ? Logic.formatFullDate(pop.info.modified) : "" }
        Line { label: "Made"; value: pop.info.created ? Logic.formatFullDate(pop.info.created) : "" }
        Line { label: "Owner"; value: pop.info.owner || "" }
        Line { label: "Access"; value: pop.one && pop.one.where ? (pop.info.access || "") : "" }
        RowLayout {
            Layout.fillWidth: true
            visible: pop.apps.length > 0
            spacing: Theme.gap
            Txt { Layout.preferredWidth: 92; text: "Opens with"; muted: true }
            UqCombo {
                Layout.fillWidth: true
                model: pop.apps.map(a => a.name)
                currentIndex: 0
                Accessible.name: "Opens with"
                // The default is first: choosing another makes it the default everywhere.
                onActivated: i => {
                    if (i > 0)
                        pop.changed(App.opener.setDefault(pop.info.mime, pop.apps[i].id) ? "" : "Couldn't make " + pop.apps[i].name + " the default.");
                }
            }
        }
        }
        PropsAccess {
            visible: pop.page === 1
            Layout.fillWidth: true
            info: pop.info
            path: pop.one ? pop.one.path : ""
            onChanged: why => pop.changed(why)
        }
        Loader {
            Layout.fillWidth: true
            active: pop.page === 2 && !!pop.one
            visible: active
            sourceComponent: PropsSums { path: pop.one.path }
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
