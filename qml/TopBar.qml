import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// The window's top: title and asking app, back and up, the path as buttons (or a typed location
// with Tab completion), the search box, the view menu and Settings. The file manager has no title line:
// there everything is on one row, with a forward button.
Rectangle {
    id: bar
    required property var dialog
    readonly property alias searchText: search.text
    readonly property string locationText: locating ? location.text : ""
    readonly property bool compact: !!dialog.manager
    property bool locating: false
    property var completions: []

    implicitHeight: col.implicitHeight + 2 * Theme.gapOut
    color: Theme.surface

    function clearSearch() { search.text = ""; }
    function setSearch(text) { search.text = text; }
    function focusSearch() { search.forceActiveFocus(); }
    function closeLocation() { locating = false; completions = []; }
    function clearAll() {
        clearSearch();
        closeLocation();
        dialog.problem = "";
    }
    function openLocation(text) {
        locating = true;
        location.text = text;
        location.forceActiveFocus();
        location.cursorPosition = location.text.length;
    }
    /// A key typed on the list: a path starts the location field, anything else searches.
    function typeAhead(text) {
        if (Logic.isPath(text)) {
            openLocation(text);
        } else {
            search.forceActiveFocus();
            search.text += text;
        }
    }
    function complete() {
        const list = dialog.fs.complete(location.text, dialog.folder, dialog.pickFolder);
        completions = list;
        if (list.length === 0)
            return;
        const common = Logic.commonPrefix(list);
        const typed = dialog.fs.resolve(location.text, dialog.folder);
        if (common.length > typed.length)
            location.text = common;
    }

    ColumnLayout {
        id: col
        anchors.fill: parent
        anchors.margins: Theme.gapOut
        spacing: Theme.gap

        RowLayout {
            id: titleRow
            Layout.fillWidth: true
            visible: !bar.compact
            spacing: Theme.gap
            Image {
                // The asking app's own icon, so it is clear who asks.
                source: "image://icon/" + (bar.dialog.req.appIcon || (bar.dialog.saving ? "document-save" : "folder-open"))
                sourceSize: Qt.size(28, 28)
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
            }
            ColumnLayout {
                spacing: 0
                Layout.fillWidth: true
                Txt {
                    Layout.fillWidth: true
                    text: bar.dialog.title
                    font.pointSize: Theme.headingSize * 0.8
                    font.weight: Font.DemiBold
                }
                Txt {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: Logic.subtitle(bar.dialog.req)
                    muted: true
                    small: true
                }
            }
            Field {
                id: search
                parent: bar.compact ? navRow : titleRow
                Layout.preferredWidth: 220
                Layout.leftMargin: bar.compact ? Theme.gap : 0
                placeholderText: "Search this folder"
                Accessible.name: "Search this folder"
                Keys.onDownPressed: bar.dialog.focusList()
                Keys.onReturnPressed: bar.dialog.accept()
                Keys.onEnterPressed: bar.dialog.accept()
            }
            Btn {
                parent: bar.compact ? navRow : titleRow
                objectName: "narrowBtn"
                iconName: "view-filter"
                checked: !!bar.dialog.viewPane && bar.dialog.viewPane.narrowing
                ToolTip.text: "Narrow by kind, date and size; saved searches (Ctrl+Shift+F)"
                Accessible.name: "Narrow the search"
                onClicked: bar.dialog.viewPane.toggleNarrow()
                Shortcut { sequence: "Ctrl+Shift+F"; onActivated: bar.dialog.viewPane.toggleNarrow() }
            }
            Btn {
                id: viewBtn
                parent: bar.compact ? navRow : titleRow
                iconName: "application-menu"
                ToolTip.text: viewMenu.visible ? "" : "View options"
                Accessible.name: "View options"
                onClicked: viewMenu.open()
                ViewMenu {
                    id: viewMenu
                    y: viewBtn.height + 4
                    manager: bar.dialog.manager ? bar.dialog : null
                    pane: bar.dialog.viewPane
                    onSettingsAsked: settings.open()
                }
            }
            Btn {
                parent: bar.compact ? navRow : titleRow
                objectName: "settingsBtn"
                iconName: "configure"
                ToolTip.text: "Settings (Ctrl+,)"
                Accessible.name: "Settings"
                onClicked: settings.open()
                Shortcut { sequence: "Ctrl+,"; onActivated: settings.open() }
                Shortcut { sequence: "F1"; onActivated: keysHelp.open() }
                SettingsPopup { id: settings; manager: bar.dialog.manager ? bar.dialog : null; onShowKeys: keysHelp.open() }
                KeysHelp { id: keysHelp }
            }
        }

        RowLayout {
            id: navRow
            Layout.fillWidth: true
            spacing: 4
            // A right click or a long press on Back or Forward lists where it can go.
            Btn {
                id: backBtn
                iconName: "go-previous"
                ToolTip.text: "Back (Alt+Left); right click for the places before"
                enabled: bar.dialog.backStack.length > 0
                onClicked: bar.dialog.back()
                onPressAndHold: backMenu.show(bar.dialog.backStack)
                Keys.onMenuPressed: backMenu.show(bar.dialog.backStack)
// uq-nav: the Menu key on the button opens the same list (Keys.onMenuPressed above)
                TapHandler { acceptedButtons: Qt.RightButton; onTapped: backMenu.show(bar.dialog.backStack) }
                HistoryMenu { id: backMenu; y: backBtn.height + 4; home: bar.dialog.fs.home; onPicked: e => bar.dialog.back(e.steps) }
            }
            Btn {
                id: forwardBtn
                visible: bar.compact
                iconName: "go-next"
                ToolTip.text: "Forward (Alt+Right); right click for the places after"
                enabled: bar.compact && bar.dialog.forwardStack.length > 0
                onClicked: bar.dialog.forward()
                onPressAndHold: forwardMenu.show(bar.dialog.forwardStack)
                Keys.onMenuPressed: forwardMenu.show(bar.dialog.forwardStack)
// uq-nav: the Menu key on the button opens the same list (Keys.onMenuPressed above)
                TapHandler { acceptedButtons: Qt.RightButton; onTapped: forwardMenu.show(bar.dialog.forwardStack) }
                HistoryMenu { id: forwardMenu; y: forwardBtn.height + 4; home: bar.dialog.fs.home; onPicked: e => bar.dialog.forward(e.steps) }
            }
            Btn {
                iconName: "go-up"
                ToolTip.text: "Up a folder (Alt+Up)"
                enabled: bar.dialog.folder !== "/"
                onClicked: bar.dialog.up()
            }
            PathCrumbs {
                visible: !bar.locating
                Layout.fillWidth: true
                path: bar.dialog.folder
                home: bar.dialog.fs.home
                onPicked: path => bar.dialog.go(path)
                onEditRequested: bar.openLocation(bar.dialog.folder === bar.dialog.fs.home ? "~/" : bar.dialog.folder + "/")
            }
            Field {
                id: location
                visible: bar.locating
                Layout.fillWidth: true
                placeholderText: "Type a path, Tab completes it"
                Accessible.name: "Location"
                Keys.onTabPressed: bar.complete()
                Keys.onEscapePressed: bar.closeLocation()
                Keys.onReturnPressed: bar.dialog.accept()
                Keys.onEnterPressed: bar.dialog.accept()
                onTextChanged: bar.completions = []
                onActiveFocusChanged: if (!activeFocus && text === "") bar.closeLocation()
            }
        }
        Txt {
            Layout.fillWidth: true
            visible: bar.locating && bar.completions.length > 1
            text: bar.completions.slice(0, 8).map(p => p.split("/").filter(s => s).pop() + (p.endsWith("/") ? "/" : "")).join("   ")
                  + (bar.completions.length > 8 ? "   …" : "")
            muted: true
            small: true
        }
    }
}
