import QtQuick
import QtQuick.Controls
import UqPortal

// What a file manager window lets you do, on the right-click menu and the usual keys: open in
// the default app, copy, cut, paste, rename, move to the trash, copy path, new folder, new file,
// select all and bookmark. Copy and paste go through the system clipboard, so they work with
// Dolphin, Nautilus and Thunar too. A text field with the keyboard keeps its own Ctrl+C/V.
Item {
    id: acts
    required property var dialog
    required property var folderModel
    readonly property var ops: App.ops
    readonly property var clip: App.clipboard
    readonly property var rows: dialog.selectedRows().map(r => folderModel.get(r)).filter(i => !!i.name)
    readonly property var paths: rows.map(i => i.path)
    readonly property bool canChange: dialog.fs.isWritableDir(dialog.folder)
    // Re-read when the folder changes, so a new folder's rights show.
    readonly property string folder: dialog.folder

    function report(err) { dialog.problem = err; }
    /// Picks `name` once the folder shows it.
    function selectName(name) { dialog.keep = [dialog.folder + "/" + name]; }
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
        if (!ops.transfer(f.paths, dialog.folder, f.cut))
            report("Wait for the last copy to finish.");
        else if (f.cut)
            clip.clear();
    }
    function rename() {
        if (rows.length !== 1)
            return;
        const it = rows[0];
        names.ask("Rename “" + it.name + "”", "Rename", it.name, name => {
            const err = ops.rename(it.path, name);
            if (err === "")
                selectName(name);
            return err;
        });
    }
    function trash() {
        if (paths.length > 0)
            report(ops.trash(paths));
    }
    function newFolder(thenOpen) {
        names.ask("New folder", "Make folder", "", name => {
            const err = dialog.fs.makeFolder(dialog.folder, name);
            if (err === "" && thenOpen)
                dialog.go(dialog.folder + "/" + name);
            else if (err === "")
                selectName(name);
            return err;
        });
    }
    function newFile() {
        names.ask("New file", "Make file", "", name => {
            const err = ops.newFile(dialog.folder, name);
            if (err === "")
                selectName(name);
            return err;
        });
    }
    function copyPath() { clip.copyText((paths.length > 0 ? paths : [dialog.folder]).join("\n")); }
    function bookmark() {
        const dirs = rows.filter(i => i.isDir).map(i => i.path);
        report(ops.bookmark(dirs.length === 1 ? dirs[0] : dialog.folder));
    }
    function selectAll() { dialog.selectAll(); }

    Connections {
        target: acts.ops
        function onFinished(error, folder) { acts.report(error); }
    }

    NamePopup { id: names }

    UqMenu {
        id: menu
        readonly property bool one: acts.rows.length === 1
        readonly property bool any: acts.rows.length > 0
        UqMenuItem { text: menu.one && acts.rows[0].isDir ? "Open folder" : "Pick"; enabled: menu.one; onTriggered: acts.dialog.activateRow(acts.dialog.selectedRows()[0]) }
        UqMenuItem { text: "Open in default app"; enabled: menu.one; onTriggered: acts.openExternally() }
        MenuSeparator {}
        UqMenuItem { text: "Cut"; keys: "Ctrl+X"; enabled: menu.any && acts.canChange; onTriggered: acts.copy(true) }
        UqMenuItem { text: "Copy"; keys: "Ctrl+C"; enabled: menu.any; onTriggered: acts.copy(false) }
        UqMenuItem { text: "Paste"; keys: "Ctrl+V"; enabled: acts.clip.hasFiles && acts.canChange && !acts.ops.busy; onTriggered: acts.paste() }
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
    Shortcut { sequence: "F2"; enabled: acts.canChange; onActivated: acts.rename() }
    Shortcut { sequences: [StandardKey.Delete]; enabled: acts.canChange; onActivated: acts.trash() }
    Shortcut { sequence: "Ctrl+D"; onActivated: acts.bookmark() }
    Shortcut { sequence: "Ctrl+Shift+N"; enabled: acts.canChange; onActivated: acts.newFolder(acts.dialog.saving || acts.dialog.pickFolder) }
    Shortcut { sequences: ["Menu", "Shift+F10"]; onActivated: acts.openMenu() }
}
