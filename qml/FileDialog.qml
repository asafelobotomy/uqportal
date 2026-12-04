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

    property string folder: req.startFolder
    property var backStack: []
    property var selected: ({})
    /// Paths to pick again once the folder reloads (what was picked, or what was just made).
    property var keep: []
    readonly property var actions: acts
    property int anchorRow: -1
    property int filterIndex: req.currentFilter
    property var choiceValues: ({})
    property string problem: ""
    /// Save: the path waiting for "Replace", or "" when nothing waits.
    property string replacing: ""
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

    FolderModel {
        id: model
        folder: win.folder
        showHidden: App.config.show_hidden === "true"
        sortKey: App.config.sort
        foldersFirst: App.config.folders_first !== "false"
        dirsOnly: win.pickFolder
        globs: win.filter ? win.filter.globs : []
        search: top.searchText
        searchBelow: App.config.search_below !== "false"
        onFolderChanged: win.clearSelection()
        onModelAboutToBeReset: if (win.keep.length === 0) win.keep = win.selectedRows().map(r => model.get(r).path)
        onModelReset: win.restoreSelection()
    }

    function go(path) {
        const p = fs.resolve(path, folder);
        // A network folder is opened without a look first: the list says if it doesn't answer.
        if (p !== "recent:" && !fs.isSlow(p) && !fs.isDir(p)) {
            problem = "“" + path + "” isn't a folder.";
            return;
        }
        if (p !== folder)
            backStack = backStack.concat([folder]);
        problem = "";
        replacing = "";
        top.clearSearch();
        folder = p.length > 1 && p.endsWith("/") ? p.slice(0, -1) : p;
        list.forceActiveFocus();
    }
    function back() {
        if (backStack.length === 0)
            return;
        const p = backStack[backStack.length - 1];
        backStack = backStack.slice(0, -1);
        folder = p;
    }
    /// Files dropped from another app: their folder, with them picked (Save takes the name).
    /// False when there is nothing to do with them.
    function dropped(paths) {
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
        keep = req.multiple ? inIt : [first];
        if (saving)
            bottom.setName(first.slice(first.lastIndexOf("/") + 1));
        if (parent !== folder)
            go(parent);
        else
            restoreSelection();
        return true;
    }
    function up() {
        if (folder === "recent:")
            go(fs.home);
        else if (folder !== "/")
            go(fs.parentOf(folder));
    }
    /// Into the list, with the first row picked when none is.
    function focusList() {
        list.forceActiveFocus();
        if (selectedRows().length === 0 && model.count > 0) {
            list.setCurrent(0);
            clickRow(0, 0);
        }
    }
    function typeAhead(text) { top.typeAhead(text); }
    function clearSelection() {
        selected = ({});
        anchorRow = -1;
    }
    function selectAll() {
        if (model.count > 0)
            selected = Logic.rangeSet(0, model.count - 1);
    }
    /// After a reload: the kept paths that are still in this folder are picked again.
    function restoreSelection() {
        const s = {};
        let last = -1;
        for (const p of keep) {
            const row = fs.parentOf(p) === folder ? model.indexOf(p.slice(p.lastIndexOf("/") + 1)) : -1;
            if (row >= 0) {
                s[row] = true;
                last = row;
            }
        }
        // Mid-load the kept paths may not be in yet: keep them for the next batch.
        if (!model.loading)
            keep = [];
        selected = s;
        anchorRow = last;
        if (last >= 0)
            list.setCurrent(last);
    }
    function selectedRows() {
        return Object.keys(selected).map(k => parseInt(k)).filter(r => selected[r]).sort((a, b) => a - b);
    }
    /// A click on `row` with `mods` (Ctrl adds, Shift extends). Many can be picked for Copy or
    /// Move to trash even when the app wants one; accept() says so then.
    function clickRow(row, mods) {
        if ((mods & Qt.ShiftModifier) && anchorRow >= 0) {
            selected = Logic.rangeSet(anchorRow, row);
        } else if (mods & Qt.ControlModifier) {
            const s = Object.assign({}, selected);
            s[row] = !s[row];
            selected = s;
            anchorRow = row;
        } else {
            const s = {};
            s[row] = true;
            selected = s;
            anchorRow = row;
        }
        const item = model.get(row);
        if (saving && item.name && !item.isDir)
            bottom.setName(item.name);
        problem = "";
    }
    /// Double click or Enter on a row: into a folder, or pick the file.
    function activateRow(row) {
        const item = model.get(row);
        if (!item.name)
            return;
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
    Shortcut { sequence: "Ctrl+1"; onActivated: App.setConfig("view", "list") }
    Shortcut { sequence: "Ctrl+2"; onActivated: App.setConfig("view", "grid") }
    Shortcut { sequences: ["Alt+Left", StandardKey.Back]; onActivated: win.back() }

    ColumnLayout {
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
                Layout.preferredWidth: 196
                Layout.fillHeight: true
                current: win.folder
                // Recent holds files: no place to save into or to pick a folder from.
                showRecent: req.kind === "open" && !req.directory
                onPicked: path => win.go(path)
                onSaid: (text, error) => { if (error) win.problem = text; else jobBar.say(text); }
            }
            Rectangle { Layout.fillHeight: true; width: 1; color: Qt.alpha(Theme.border, 0.5) }
            FileList {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                dialog: win
                folderModel: model
            }
            Preview {
                Layout.preferredWidth: 240
                Layout.fillHeight: true
                dialog: win
                folderModel: model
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
        dialog: win
        folderModel: model
    }

    Component.onCompleted: {
        if (saving && req.currentName)
            bottom.setName(req.currentName);
        if (saving)
            bottom.focusName();
        else
            list.forceActiveFocus();
    }
}
