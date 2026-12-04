import QtQuick
import QtQuick.Controls
import UqPortal

// What the picker and the file manager let you do, on the right-click menu and the usual keys: open in
// the default app, copy, cut, paste, rename, move to the trash, copy path, new folder, new file,
// select all and bookmark. Copy and paste go through the system clipboard, so they work with
// Dolphin, Nautilus and Thunar too. A text field with the keyboard keeps its own Ctrl+C/V.
// Everything that changes a file goes through App.jobs, so Ctrl+Z takes it back.
Item {
    id: acts
    /// The folder on show (the current tab's) and the window around it.
    required property var pane
    required property var host
    readonly property var folderModel: pane ? pane.model : null
    readonly property var ops: App.ops
    readonly property var jobs: App.jobs
    readonly property var clip: App.clipboard
    readonly property var rows: pane ? pane.selectedItems() : []
    readonly property var paths: rows.map(i => i.path)
    // From the folder's load (off the window's thread), so a network folder never holds it up.
    readonly property bool canChange: !!folderModel && folderModel.writable

    function report(err) { host.problem = err; }
    /// Picks `name` once the folder shows it.
    function selectName(name) { pane.keep = [pane.folder + "/" + name]; }
    function openMenu() { menu.popup(); }

    function openExternally() {
        if (paths.length === 1 && !clip.openExternally(paths[0]))
            report("Couldn't open “" + rows[0].name + "” in another app.");
    }
    function copy(cut) {
        if (paths.length > 0)
            clip.copyFiles(paths, cut);
    }
    function paste() {
        const f = clip.files();
        if (f.paths.length === 0)
            return;
        jobs.transfer(f.paths, pane.folder, f.cut);
        if (f.cut)
            clip.clear();
    }
    function rename() {
        if (rows.length !== 1)
            return;
        const it = rows[0];
        names.ask("Rename “" + it.name + "”", "Rename", it.name, name => {
            const err = jobs.rename(it.path, name);
            if (err === "")
                selectName(name);
            return err;
        });
    }
    function trash() {
        if (paths.length > 0)
            report(jobs.trash(paths));
    }
    function newFolder(thenOpen) {
        names.ask("New folder", "Make folder", "", name => {
            const err = jobs.newFolder(pane.folder, name);
            if (err === "" && thenOpen)
                pane.go(pane.folder + "/" + name);
            else if (err === "")
                selectName(name);
            return err;
        });
    }
    function newFile() {
        names.ask("New file", "Make file", "", name => {
            const err = jobs.newFile(pane.folder, name);
            if (err === "")
                selectName(name);
            return err;
        });
    }
    function copyPath() { clip.copyText((paths.length > 0 ? paths : [pane.folder]).join("\n")); }
    function bookmark() {
        const dirs = rows.filter(i => i.isDir).map(i => i.path);
        report(ops.bookmark(dirs.length === 1 ? dirs[0] : pane.folder));
    }
    function selectAll() { pane.selectAll(); }
    function undo() { report(jobs.undo()); }

    Connections {
        target: acts.jobs
        function onFinished(error, folder, note) { acts.report(error); }
    }

    NamePopup { id: names }
    ConflictPopup {}

    UqMenu {
        id: menu
        readonly property bool one: acts.rows.length === 1
        readonly property bool any: acts.rows.length > 0
        UqMenuItem { text: menu.one && acts.rows[0].isDir ? "Open folder" : acts.host.openLabel; enabled: menu.one; onTriggered: acts.pane.activateRow(acts.pane.selectedRows()[0]) }
        UqMenuItem {
            text: acts.host.manager ? "Open in new tab" : "Open in default app"
            enabled: menu.one && (!acts.host.manager || acts.rows[0].isDir)
            onTriggered: acts.host.manager ? acts.host.openTab(acts.paths[0], "") : acts.openExternally()
        }
        MenuSeparator {}
        UqMenuItem {
            text: acts.jobs.undoLabel === "" ? "Undo" : "Undo " + acts.jobs.undoLabel.charAt(0).toLowerCase() + acts.jobs.undoLabel.slice(1)
            keys: "Ctrl+Z"
            enabled: acts.jobs.undoLabel !== ""
            onTriggered: acts.undo()
        }
        UqMenuItem { text: "Cut"; keys: "Ctrl+X"; enabled: menu.any && acts.canChange; onTriggered: acts.copy(true) }
        UqMenuItem { text: "Copy"; keys: "Ctrl+C"; enabled: menu.any; onTriggered: acts.copy(false) }
        UqMenuItem { text: "Paste"; keys: "Ctrl+V"; enabled: acts.clip.hasFiles && acts.canChange; onTriggered: acts.paste() }
        UqMenuItem { text: "Copy path"; onTriggered: acts.copyPath() }
        MenuSeparator {}
        UqMenuItem { text: "Rename…"; keys: "F2"; enabled: menu.one && acts.canChange; onTriggered: acts.rename() }
        UqMenuItem { text: "Move to trash"; keys: "Delete"; enabled: menu.any && acts.canChange; onTriggered: acts.trash() }
        MenuSeparator {}
        UqMenuItem { text: "New folder…"; keys: "Ctrl+Shift+N"; enabled: acts.canChange; onTriggered: acts.newFolder(false) }
        UqMenuItem { text: "New file…"; enabled: acts.canChange; onTriggered: acts.newFile() }
        UqMenuItem { text: "Select all"; keys: "Ctrl+A"; onTriggered: acts.selectAll() }
        UqMenuItem { text: "Add to bookmarks"; keys: "Ctrl+D"; onTriggered: acts.bookmark() }
        UqMenuItem {
            text: "Show hidden files"
            keys: "Ctrl+H"
            checkable: true
            checked: App.config.show_hidden === "true"
            onTriggered: App.setConfig("show_hidden", checked ? "true" : "false")
        }
    }

    // Window-wide keys. A focused text field takes Ctrl+C/X/V/A and Delete first.
    Shortcut { sequences: [StandardKey.Copy]; onActivated: acts.copy(false) }
    Shortcut { sequences: [StandardKey.Cut]; enabled: acts.canChange; onActivated: acts.copy(true) }
    Shortcut { sequences: [StandardKey.Paste]; enabled: acts.canChange; onActivated: acts.paste() }
    Shortcut { sequences: [StandardKey.SelectAll]; onActivated: acts.selectAll() }
    Shortcut { sequences: [StandardKey.Undo]; enabled: acts.jobs.undoLabel !== ""; onActivated: acts.undo() }
    Shortcut { sequence: "F2"; enabled: acts.canChange; onActivated: acts.rename() }
    Shortcut { sequences: [StandardKey.Delete]; enabled: acts.canChange; onActivated: acts.trash() }
    Shortcut { sequence: "Ctrl+D"; onActivated: acts.bookmark() }
    Shortcut { sequence: "Ctrl+Shift+N"; enabled: acts.canChange; onActivated: acts.newFolder(acts.host.saving || acts.host.pickFolder) }
    Shortcut { sequences: ["Menu", "Shift+F10"]; onActivated: acts.openMenu() }
}
