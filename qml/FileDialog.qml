import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import UqPortal
import "logic.js" as Logic

// The file picker: Open (one or many files, or a folder), Save, and Save files (a folder for
// several). `ctl.req` is the request (service.cpp's reqToMap); the answer goes back through
// ctl.accept([paths, choices, filterIndex]) or ctl.cancel().
Window {
    id: win
    required property QtObject ctl
    readonly property var req: ctl.req
    readonly property bool saving: req.kind === "save"
    readonly property bool pickFolder: req.directory || req.kind === "savemany"
    readonly property var fs: App.fs

    readonly property alias folder: pane.folder
    readonly property alias backStack: pane.backStack
    readonly property var actions: acts
    property int filterIndex: req.currentFilter
    property var choiceValues: ({})
    property string problem: ""
    /// Save: the path waiting for "Replace", or "" when nothing waits.
    property string replacing: ""
    readonly property var model: pane.model
    readonly property var viewPane: pane
    readonly property string openLabel: "Pick"
    readonly property bool manager: false
    readonly property var filter: filterIndex >= 0 ? req.filters[filterIndex] : null

    title: Logic.title(req)
    width: 980
    height: 620
    minimumWidth: 640
    minimumHeight: 420
    color: Theme.bg
    flags: Qt.Dialog
    modality: req.modal ? Qt.ApplicationModal : Qt.NonModal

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
    function back(steps) { pane.back(steps); }
    function forward(steps) { pane.forward(steps); }
    function up() { pane.up(); }
    function focusList() { pane.focusList(); }
    function selectedRows() { return pane.selectedRows(); }
    function clickRow(row, mods) { pane.clickRow(row, mods); }
    /// Files dropped from another app: their folder, with them picked (Save takes the name).
    /// False when there is nothing to do with them.
    function dropped(paths, onto, copy) {
        const first = paths[0];
        const kind = fs.kind(first);
        if (kind === "folder" && paths.length === 1) {
            go(first);
            return true;
        }
        if (kind !== "file")
            return false;
        const parent = fs.parentOf(first);
        const inIt = paths.filter(p => fs.parentOf(p) === parent);
        pane.keep = req.multiple ? inIt : [first];
        if (saving)
            bottom.setName(first.slice(first.lastIndexOf("/") + 1));
        if (parent !== folder)
            go(parent);
        else
            pane.restoreSelection();
        return true;
    }
    function typeAhead(text) { top.typeAhead(text); }
    function setSearch(text) { top.setSearch(text); }
    /// A click on a row. Many can be picked for Copy or Move to trash even when the app wants
    /// one; accept() says so then.
    function rowClicked(item) {
        if (saving && item.name && !item.isDir)
            bottom.setName(item.name);
        problem = "";
    }
    /// Double click or Enter on a row: into a folder, or pick the file.
    function rowActivated(row) {
        const item = model.get(row);
        if (item.isDir && !(req.directory && selectedRows().length > 1)) {
            go(item.path);
            return;
        }
        clickRow(row, 0);
        accept();
    }

    function finish(paths) {
        ctl.accept([paths, Logic.choiceAnswers(req.choices, choiceValues), filterIndex]);
    }
    function accept() {
        problem = "";
        if (top.locationText !== "") {
            const p = fs.resolve(top.locationText, folder);
            const kind = fs.kind(p);
            // A network path that doesn't answer is opened as a folder: the list says it's waiting.
            if (kind === "folder" || kind === "waiting") {
                top.closeLocation();
                go(p);
                return;
            }
            if (req.kind === "open" && !req.directory && kind === "file") {
                finish([p]);
                return;
            }
            problem = "There's nothing at “" + top.locationText + "”.";
            return;
        }
        // Enter in the search box with nothing picked takes the first match.
        if (top.searchText !== "" && selectedRows().length === 0 && model.count > 0)
            clickRow(0, 0);
        if (saving)
            return acceptSave();
        if (req.kind === "savemany")
            return acceptSaveMany();
        const rows = selectedRows().map(r => model.get(r));
        if (req.directory) {
            const dirs = rows.filter(i => i.isDir).map(i => i.path);
            if (dirs.length > 1 && !req.multiple) {
                problem = "Pick just one folder.";
                return;
            }
            finish(dirs.length > 0 ? (req.multiple ? dirs : [dirs[0]]) : [folder]);
            return;
        }
        if (rows.length === 1 && rows[0].isDir) {
            go(rows[0].path);
            return;
        }
        const files = rows.filter(i => !i.isDir).map(i => i.path);
        if (files.length > 1 && !req.multiple) {
            problem = "Pick just one file.";
            return;
        }
        if (files.length === 0) {
            problem = req.multiple ? "Pick one or more files first." : "Pick a file first.";
            return;
        }
        finish(files);
    }
    function acceptSave() {
        const name = bottom.name.trim();
        if (name.indexOf("/") >= 0 || name === "~") {
            const p = fs.resolve(name, folder);
            if (fs.isDir(p)) {
                bottom.setName("");
                go(p);
                return;
            }
        }
        const bad = fs.nameProblem(name);
        if (bad !== "") {
            problem = bad;
            return;
        }
        const target = fs.resolve(name, folder);
        if (fs.isDir(target)) {
            bottom.setName("");
            go(target);
            return;
        }
        if (!fs.isWritableDir(fs.parentOf(target))) {
            problem = "You can't save in this folder. Pick another one.";
            return;
        }
        if (fs.exists(target) && replacing !== target) {
            replacing = target;
            return;
        }
        finish([target]);
    }
    function acceptSaveMany() {
        if (!fs.isWritableDir(folder)) {
            problem = "You can't save in this folder. Pick another one.";
            return;
        }
        const clash = req.files.filter(n => fs.exists(folder + "/" + n));
        if (clash.length > 0 && replacing !== folder) {
            replacing = folder;
            return;
        }
        finish([folder]);
    }

    Shortcut { sequences: [StandardKey.Cancel]; onActivated: top.locationText !== "" || top.searchText !== "" ? top.clearAll() : ctl.cancel() }
    Shortcut { sequence: "Ctrl+L"; onActivated: top.openLocation(win.folder === fs.home ? "~/" : win.folder + "/") }
    Shortcut { sequence: "Ctrl+H"; onActivated: App.setConfig("show_hidden", model.showHidden ? "false" : "true") }
    Shortcut { sequences: ["Alt+Up"]; onActivated: win.up() }
    Shortcut { sequence: "Alt+Home"; onActivated: win.go(fs.home) }
    Shortcut { sequence: "Ctrl+1"; onActivated: pane.setView("view", "list") }
    Shortcut { sequence: "Ctrl+2"; onActivated: pane.setView("view", "grid") }
    Shortcut { sequence: "Ctrl+3"; onActivated: pane.setView("view", "columns") }
    Shortcut { sequences: [StandardKey.ZoomIn, "Ctrl+="]; onActivated: pane.zoom(1) }
    Shortcut { sequences: [StandardKey.ZoomOut]; onActivated: pane.zoom(-1) }
    Shortcut { sequence: "Ctrl+0"; onActivated: pane.zoom(0) }
    Shortcut { sequence: "Alt+Left"; onActivated: win.back() }
    Shortcut { sequence: "Alt+Right"; onActivated: win.forward() }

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
                // Recent holds files: no place to save into or to pick a folder from.
                showRecent: req.kind === "open" && !req.directory && App.config.show_recent !== "false"
                onPicked: path => win.go(path)
                onSaid: (text, error) => { if (error) win.problem = text; else jobBar.say(text); }
            }
            SideHandle { side: sidebar }
            Pane {
                id: pane
                Layout.fillWidth: true
                Layout.fillHeight: true
                host: win
                folder: win.req.startFolder
                search: top.searchText
                onSaid: problem => win.problem = problem
                onNoted: text => jobBar.say(text)
                onNavigated: {
                    win.problem = "";
                    win.replacing = "";
                    top.clearSearch();
                }
            }
        }
        JobBar { id: jobBar; Layout.fillWidth: true }
        Rectangle { Layout.fillWidth: true; height: 1; color: Qt.alpha(Theme.border, 0.5) }
        Footer {
            id: bottom
            Layout.fillWidth: true
            dialog: win
        }
    }
    FileActions {
        id: acts
        pane: pane
        host: win
    }

    Component.onCompleted: {
        if (saving && req.currentName)
            bottom.setName(req.currentName);
        if (saving)
            bottom.focusName();
        else
            pane.forceActiveFocus();
    }
}
