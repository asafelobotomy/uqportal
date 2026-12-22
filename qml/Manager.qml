import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import UqPortal
import "logic.js" as Logic

// The file manager window (`uqportal [folder…]`): the picker's folder view (Pane.qml) once per
// tab, with the same places, search, preview and file menu around it. A double click opens a
// folder here and a file in its app. manager.cpp calls openTab() for each path it is given.
Window {
    id: win
    readonly property bool manager: true
    readonly property var fs: App.fs
    // What the shared parts ask a window: this one picks nothing and filters nothing.
    readonly property var req: ({ kind: "open", multiple: true })
    readonly property bool saving: false
    readonly property bool pickFolder: false
    readonly property var filter: null
    readonly property string openLabel: "Open"
    readonly property var actions: acts

    property int current: 0
    /// Two folders side by side (F3): the tab on the left, a second folder on the right.
    property bool split: false
    /// Which of the two the window works on (the bar, the keys, the menu, paste).
    property bool onRight: false
    /// The folder view the window works on; null only before the first tab is made.
    property var pane: null
    readonly property var viewPane: pane
    /// manager.cpp: opens more windows (openWindow).
    property var files: null
    readonly property string rightFolder: splitPane.folder
    readonly property int closedTabs: session.closed.length
    function reopenTab() { session.reopen(); }
    /// The side list shows the folder tree instead of the places (F7).
    readonly property bool tree: sidebar.tree
    function toggleTree() { sidebar.tree = !sidebar.tree; }
    /// The other side while split, else null: where "Copy to other side" goes.
    readonly property var other: !split ? null : onRight ? (current < panes.count ? panes.itemAt(current) : null) : splitPane
    property var titles: []
    property var icons: []
    property string problem: ""
    // For the tabs: inside them `top` is an Item's own anchor, not the bar.
    readonly property string searchText: top.searchText
    function clearBar() { top.clearAll(); }
    readonly property string folder: pane ? pane.folder : ""
    readonly property var backStack: pane ? pane.backStack : []
    readonly property var forwardStack: pane ? pane.forwardStack : []

    title: titles[current] || "uQportal"
    width: 1120
    height: 700
    minimumWidth: 640
    minimumHeight: 420
    color: Theme.bg

    palette.window: Theme.bg
    palette.base: Theme.surface
    palette.alternateBase: Theme.surfaceAlt
    palette.text: Theme.text
    palette.windowText: Theme.text
    palette.buttonText: Theme.text
    palette.button: Theme.surfaceAlt
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.accentText
    palette.mid: Theme.border
    palette.dark: Theme.border
    palette.light: Theme.overlay

    function go(path) { pane.go(path); }
    function back() { pane.back(); }
    function forward() { pane.forward(); }
    function up() { pane.up(); }
    function focusList() { pane.focusList(); }
    function typeAhead(text) { top.typeAhead(text); }
    /// A passing note at the bottom (not a problem).
    function say(text) { jobBar.say(text); }
    function rowClicked(item) { problem = ""; }
    /// Double click or Enter: into a folder, or the file in the app that opens it.
    function rowActivated(row) {
        const item = pane.model.get(row);
        if (pane.trash)
            problem = "“" + item.name + "” is in the trash. Restore it first to open it.";
        else if (item.isDir)
            pane.go(item.path);
        else if (pane.inArchive)
            actions.openFromArchive(item);
        else if (App.jobs.unpacks(item.path) && Logic.browsesArchive(App.opener.appsFor(item.mime)))
            pane.go("archive:" + item.path);
        else if (!App.opener.open([item.path], item.mime) && !App.clipboard.openExternally(item.path))
            problem = "Couldn't open “" + item.name + "”. No app is set to open it.";
    }
    /// Files let go over the list: into the folder row under them, else into this folder. They
    /// move within a drive and copy to another one, or copy when Ctrl is held.
    function dropped(paths, onto, copy) {
        const target = onto !== "" && paths.indexOf(onto) < 0 ? onto : folder;
        if (target.indexOf("recent:") === 0 || target.indexOf("changed:") === 0 || target.indexOf("archive:") === 0 || paths.length === 0)
            return false;
        if (target === "trash:") {
            problem = App.jobs.trash(paths);
            return true;
        }
        App.jobs.transfer(paths, target, !copy && fs.sameDrive(paths[0], target));
        return true;
    }
    /// For Logic's titles and path buttons: the network place `folder` is in.
    function net(folder) { return App.network.placeFor(folder); }
    /// Enter in the location or the search box.
    function accept() {
        problem = "";
        // A network address is connected first; its folder shows once it answers.
        if (top.locationText !== "" && App.network.addressOf(top.locationText) !== "") {
            const address = top.locationText;
            top.closeLocation();
            sidebar.connectTo(address);
            return;
        }
        if (top.locationText !== "") {
            const p = fs.resolve(top.locationText, folder);
            const kind = fs.kind(p);
            if (kind === "") {
                problem = "There's nothing at “" + top.locationText + "”.";
                return;
            }
            top.closeLocation();
            if (kind === "file")
                show(fs.parentOf(p), p);
            else
                go(p);
            return;
        }
        if (top.searchText === "" || pane.model.count === 0)
            return;
        if (pane.selectedRows().length === 0)
            pane.clickRow(0, 0);
        pane.activateRow(pane.selectedRows()[0]);
    }
    /// `folder` in this tab, with `select` (a path in it) picked.
    function show(folder, select) {
        pane.keep = [select];
        if (folder === pane.folder)
            pane.restoreSelection();
        else
            pane.go(folder);
    }
    /// A tab for `folder`, with `select` picked when given. A folder that already has a tab is
    /// shown in that one.
    function openTab(folder, select) {
        for (let i = 0; i < panes.count; i++) {
            if (panes.itemAt(i).folder === folder) {
                current = i;
                if (select)
                    show(folder, select);
                return;
            }
        }
        tabs.append({ start: folder, select: select || "" });
        current = tabs.count - 1;
    }
    /// "Properties" asked for by another app (FileManager1.ShowItemProperties).
    function showProperties(path) { acts.propertiesOf(path); }
    /// Closes tab `i` (the window, when it is the last); `moved`: it lives on in another window.
    function closeTab(i, moved) {
        if (tabs.count <= 1) {
            win.close();
            return;
        }
        if (!moved)
            session.remember(i);
        tabs.remove(i);
        if (i < current || current >= tabs.count)
            current--;
        sync();
    }
    function newTab() {
        tabs.append({ start: win.folder, select: "" });
        current = tabs.count - 1;
    }
    /// Moves the shown tab one place left (-1) or right.
    function moveTab(by) {
        const to = current + by;
        if (to < 0 || to >= tabs.count)
            return;
        tabs.move(current, to, 1);
        current = to;
        sync();
    }
    function step(by) { current = (current + by + tabs.count) % tabs.count; }
    /// The tabs from last time (manager.cpp, for `uqportal` with no folder).
    function restoreTabs() { return session.restore(); }
    function splitOn(folder) {
        if (!split)
            toggleSplit();
        splitPane.folder = folder;
        side(false);
    }
    function toggleSplit() {
        if (!split) {
            splitPane.backStack = [];
            splitPane.forwardStack = [];
            splitPane.folder = pane.listed ? fs.home : folder;
        }
        split = !split;
        side(split);
    }
    /// Works on the right side (or the left).
    function side(right) {
        onRight = right && split;
        top.clearAll();
        sync();
        if (pane)
            pane.forceActiveFocus();
    }
    function sync() {
        pane = split && onRight ? splitPane : current < panes.count ? panes.itemAt(current) : null;
        const t = [], ic = [];
        for (let i = 0; i < panes.count; i++) {
            const f = panes.itemAt(i).folder;
            t.push(Logic.tabTitle(f, fs.home, net(f)));
            ic.push(Logic.tabIcon(f, fs.home, net(f)));
        }
        titles = t;
        icons = ic;
        session.changed();
    }
    onCurrentChanged: {
        onRight = false;
        top.clearAll();
        sync();
        if (pane)
            pane.forceActiveFocus();
    }
    // A copy or move in flight ends with the window: say so instead.
    onClosing: close => {
        if (App.jobs.busy) {
            close.accepted = false;
            problem = "Still copying or moving files. Wait for it to finish, or stop it first.";
        } else {
            session.save();
        }
    }

    ListModel { id: tabs }
    TabSession { id: session; win: win; tabs: tabs; panes: panes }

    Shortcut { sequences: [StandardKey.Cancel]; onActivated: top.clearAll() }
    Shortcut { sequence: "Ctrl+L"; onActivated: top.openLocation(win.folder === fs.home ? "~/" : win.folder + "/") }
    Shortcut { sequences: [StandardKey.Find]; onActivated: top.focusSearch() }
    Shortcut { sequence: "Ctrl+H"; onActivated: App.setConfig("show_hidden", App.config.show_hidden === "true" ? "false" : "true") }
    Shortcut { sequences: ["Alt+Up"]; onActivated: win.up() }
    Shortcut { sequence: "Alt+Home"; onActivated: win.go(fs.home) }
    Shortcut { sequence: "Alt+Left"; onActivated: win.back() }
    Shortcut { sequence: "Alt+Right"; onActivated: win.forward() }
    Shortcut { sequence: "Ctrl+1"; onActivated: win.pane.setView("view", "list") }
    Shortcut { sequence: "Ctrl+2"; onActivated: win.pane.setView("view", "grid") }
    Shortcut { sequence: "Ctrl+3"; onActivated: win.pane.setView("view", "columns") }
    Shortcut { sequences: [StandardKey.ZoomIn, "Ctrl+="]; onActivated: win.pane.zoom(1) }
    Shortcut { sequences: [StandardKey.ZoomOut]; onActivated: win.pane.zoom(-1) }
    Shortcut { sequence: "Ctrl+0"; onActivated: win.pane.zoom(0) }
    Shortcut { sequences: [StandardKey.Refresh]; onActivated: win.pane.model.reload() }
    Shortcut { sequences: [StandardKey.AddTab]; onActivated: win.newTab() }
    Shortcut { sequence: "Ctrl+Shift+PgUp"; onActivated: win.moveTab(-1) }
    Shortcut { sequence: "Ctrl+Shift+PgDown"; onActivated: win.moveTab(1) }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.closeTab(win.current) }
    Shortcut { sequence: "Ctrl+Shift+T"; onActivated: session.reopen() }
    Shortcut { sequence: "F7"; onActivated: win.toggleTree() }
    Shortcut { sequences: [StandardKey.New]; onActivated: if (win.files) win.files.openWindow([win.folder]) }
    Shortcut { sequences: ["Ctrl+Tab", "Ctrl+PgDown"]; onActivated: win.step(1) }
    Shortcut { sequences: ["Ctrl+Shift+Tab", "Ctrl+PgUp"]; onActivated: win.step(-1) }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "F3"; onActivated: win.toggleSplit() }
    Shortcut { sequence: "F6"; enabled: win.split; onActivated: win.side(!win.onRight) }

    ColumnLayout {
        // The mouse's own Back and Forward buttons, anywhere in the window.
// uq-nav: Alt+Left and Alt+Right are Back and Forward (Shortcuts above)
        TapHandler {
            acceptedButtons: Qt.BackButton | Qt.ForwardButton
            onTapped: (point, button) => button === Qt.BackButton ? win.back() : win.forward()
        }
        anchors.fill: parent
        spacing: 0

        TopBar {
            id: top
            Layout.fillWidth: true
            dialog: win
        }
        TabStrip {
            Layout.fillWidth: true
            visible: tabs.count > 1
            titles: win.titles
            current: win.current
            onPicked: i => win.current = i
            icons: win.icons
            onClosed: i => win.closeTab(i)
            onMenuAsked: i => session.openMenu(i)
            onAdded: win.newTab()
            onDropped: (i, urls, copy) => {
                const paths = Logic.pathsFromUris(urls);
                const onto = panes.itemAt(i).folder;
                if (paths.length > 0 && paths.indexOf(onto) < 0)
                    win.dropped(paths, onto, copy);
            }
        }
        Rectangle { Layout.fillWidth: true; height: 1; color: Qt.alpha(Theme.border, 0.5) }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Sidebar {
                id: sidebar
                Layout.preferredWidth: 196
                Layout.fillHeight: true
                current: win.folder
                showTrash: true
                showRecent: App.config.show_recent !== "false"
                manageDrives: true
                takesDrops: true
                tabs: true
                canTree: true
                onPickedTab: path => win.openTab(path)
                onDropped: (paths, onto, copy) => win.dropped(paths, onto, copy)
                onPicked: path => win.go(path)
                onSaid: (text, error) => { if (error) win.problem = text; else jobBar.say(text); }
            }
            SideHandle { side: sidebar }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 100
                spacing: 0
                SideName { onRightSide: false }
                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: win.current
                    Repeater {
                        id: panes
                        model: tabs
                        onItemAdded: (index, item) => {
                            win.sync();
                            if (index === win.current)
                                item.forceActiveFocus();
                        }
                        Pane {
                            required property int index
                            required property string start
                            required property string select
                            host: win
                            folder: start
                            keep: select !== "" ? [select] : []
                            search: index === win.current && !win.onRight ? win.searchText : ""
                            onFolderChanged: win.sync()
                            onSaid: problem => win.problem = problem
                            onNavigated: if (index === win.current && !win.onRight) win.clearBar()
                            onFocused: if (index === win.current && win.onRight) win.side(false)
                        }
                    }
                }
            }
            Rectangle { Layout.fillHeight: true; width: 1; visible: win.split; color: Qt.alpha(Theme.border, 0.5) }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 100
                visible: win.split
                spacing: 0
                SideName { onRightSide: true }
                Pane {
                    id: splitPane
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    host: win
                    search: win.onRight ? win.searchText : ""
                    onSaid: problem => win.problem = problem
                    onNavigated: if (win.onRight) win.clearBar()
                    onFocused: if (win.split && !win.onRight) win.side(true)
                }
            }
        }
        JobBar { id: jobBar; Layout.fillWidth: true }
        Rectangle { Layout.fillWidth: true; height: 1; color: Qt.alpha(Theme.border, 0.5) }
        StatusBar {
            Layout.fillWidth: true
            pane: win.pane
            problem: win.problem
            asAdmin: acts.asAdmin
            onDismissed: win.problem = ""
        }
    }
    // Over each side while split: which folder it shows, marked on the side the window works on.
    // A click works on that side.
    component SideName: Rectangle {
        id: name
        required property bool onRightSide
        readonly property bool mine: win.onRight === onRightSide
        readonly property var shown: onRightSide ? splitPane : win.current < panes.count ? panes.itemAt(win.current) : null
        Layout.fillWidth: true
        implicitHeight: 28
        visible: win.split
        color: mine ? Theme.selection : Theme.surface
        Txt {
            anchors.fill: parent
            anchors.leftMargin: 14
            anchors.rightMargin: 10
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideMiddle
            small: true
            muted: !name.mine
            font.weight: name.mine ? Font.DemiBold : Font.Normal
            text: name.shown ? (name.shown.listed ? Logic.tabTitle(name.shown.folder, win.fs.home, win.net(name.shown.folder)) : Logic.tilde(name.shown.folder, win.fs.home)) : ""
        }
// uq-nav: F6 moves to the other side (Shortcut above)
        TapHandler { onTapped: win.side(name.onRightSide) }
    }
    FileActions {
        id: acts
        pane: win.pane
        host: win
    }
}
