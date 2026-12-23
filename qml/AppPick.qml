import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// "Other app…" in Open with: every installed app that takes files, to search and pick from.
// Type to search, arrows move, Enter opens the files in the app picked. "Always" (Alt+A) makes
// it the app for that kind of file from now on. With bindaru installed, "Find an app…" looks
// for one to install.
Popup {
    id: pop
    property var paths: []
    property string mime
    property string fileName
    property var all: []
    readonly property var apps: Logic.filterApps(all, search.text)
    signal opened_(bool ok, string name)

    function show(paths_, mime_, fileName_) {
        paths = paths_;
        mime = mime_;
        fileName = fileName_;
        all = App.opener.allApps();
        search.text = "";
        always.checked = false;
        list.currentIndex = 0;
        open();
        search.forceActiveFocus();
    }
    function pick() {
        const app = apps[list.currentIndex];
        if (!app)
            return;
        if (always.checked && mime !== "")
            App.opener.setDefault(mime, app.id);
        const ok = App.opener.openWith(app.id, paths);
        close();
        opened_(ok, app.name);
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(460, parent.width - 40)
    height: Math.min(520, parent.height - 40)
    modal: true
    focus: true
    padding: Theme.gapOut
    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.color: Qt.alpha(Theme.border, 0.7)
    }
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.bg, 0.5) }
    Shortcut { sequence: "Alt+A"; enabled: pop.opened; onActivated: always.toggle() }

    contentItem: ColumnLayout {
        spacing: Theme.gap
        Txt { text: "Open with another app"; font.weight: Font.DemiBold }
        Field {
            id: search
            objectName: "appSearch"
            Layout.fillWidth: true
            placeholderText: "Search apps"
            Accessible.name: "Search apps"
            onTextChanged: list.currentIndex = 0
            Keys.onDownPressed: list.incrementCurrentIndex()
            Keys.onUpPressed: list.decrementCurrentIndex()
            Keys.onReturnPressed: pop.pick()
            Keys.onEnterPressed: pop.pick()
        }
        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: pop.apps
            spacing: 2
            boundsBehavior: Flickable.StopAtBounds
            Accessible.role: Accessible.List
            Accessible.name: "Apps"
            ScrollBar.vertical: UqScrollBar {}
            delegate: ItemDelegate {
                id: row
                required property var modelData
                required property int index
                width: ListView.view.width - ListView.view.ScrollBar.vertical.room
                height: 48
                hoverEnabled: true
                Accessible.name: modelData.name
                background: UqPick { id: mark; selected: row.ListView.isCurrentItem; hovered: row.hovered }
                contentItem: RowLayout {
                    spacing: Theme.gap + 2
                    Image { source: "image://icon/" + row.modelData.icon; sourceSize: Qt.size(28, 28); Layout.leftMargin: 4 }
                    ColumnLayout {
                        spacing: 0
                        Layout.fillWidth: true
                        Txt { Layout.fillWidth: true; text: row.modelData.name; color: mark.ink; elide: Text.ElideRight }
                        Txt {
                            Layout.fillWidth: true
                            visible: text !== ""
                            text: row.modelData.comment || ""
                            color: mark.ink
                            opacity: 0.7
                            small: true
                            elide: Text.ElideRight
                        }
                    }
                }
                onClicked: list.currentIndex = index
                onDoubleClicked: { list.currentIndex = index; pop.pick(); }
            }
            Txt {
                anchors.centerIn: parent
                visible: pop.apps.length === 0
                text: search.text === "" ? "No app that opens files is installed." : "No app is called that."
                muted: true
            }
        }
        CheckBox {
            id: always
            visible: pop.mime !== ""
            text: "Always open this kind of file with it (Alt+A)"
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap
            Btn {
                objectName: "findApp"
                visible: App.opener.canFindApp()
                text: "Find an app…"
                ToolTip.text: "Look for one to install, in bindaru"
                onClicked: {
                    const ok = App.opener.findApp(pop.mime, pop.fileName);
                    pop.close();
                    pop.opened_(ok, "bindaru");
                }
            }
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; onClicked: pop.close() }
            Btn { text: "Open"; primary: true; enabled: pop.apps.length > 0; onClicked: pop.pick() }
        }
    }
}
