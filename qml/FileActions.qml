import QtQuick
import QtQuick.Controls
import UqPortal
import "logic.js" as Logic

// What the picker and the file manager let you do, on the right-click menu and the usual keys: open in
// the default app, copy, cut, paste, rename, move to the trash, copy path, new folder, new file,
// select all and bookmark; in the file manager also unpacking an archive and packing a new one. Copy and paste go through the system clipboard, so they work with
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
    readonly property bool mine: !!folderModel && folderModel.writable
    /// A folder on this computer that only the administrator may change: the file manager does
    /// the plain changes there after the password (App.admin), with no undo and no trash.
    readonly property bool asAdmin: !!host.manager && !!folderModel && !folderModel.loading && !mine && !inTrash
                                    && !pane.listed && App.admin.available && !App.fs.isSlow(pane.folder)
    readonly property bool canChange: mine || asAdmin
    readonly property bool inTrash: !!pane && pane.trash

    function report(err) { host.problem = err; }
    function sudo(verb, args) {
        App.admin.run(verb, args, pane.folder);
        return "";
    }
    /// Picks `name` once the folder shows it.
    function selectName(name) { pane.keep = [pane.folder + "/" + name]; }
    function openMenu() {
        if (inTrash) {
            trashMenu.popup();
            return;
        }
        fillOpens();
        menu.popup();
    }
    /// "Open with" and "Actions" for what is selected now (the file manager's menu only); with
    /// nothing selected, Actions are the folder's own.
    function fillOpens() {
        const sel = host.manager ? rows : [];
        openWith.mime = Logic.sharedMime(sel);
        openWith.entries = openWith.mime === "" ? [] : App.opener.appsFor(openWith.mime);
        always.entries = openWith.entries.length > 1 ? openWith.entries : [];
        const here = !!host.manager && sel.length === 0 && !pane.listed;
        actions.targets = here ? [pane.folder] : sel.map(i => i.path);
        actions.entries = here ? App.opener.actionsFor(["inode/directory"], [true])
                               : sel.length === 0 ? [] : App.opener.actionsFor(sel.map(i => i.mime), sel.map(i => i.isDir));
        templates.entries = host.manager && mine ? ops.templates() : [];
        const base = Logic.archiveBase(sel);
        packs.entries = mine && base !== "" ? jobs.packFormats().map(f => ({ name: base + "." + f })) : [];
    }
    function started(ok, what) {
        if (!ok)
            report("Couldn't start “" + what + "”.");
    }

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
        if (asAdmin)
            sudo(f.cut ? "move" : "copy", [pane.folder].concat(f.paths));
        else
            jobs.transfer(f.paths, pane.folder, f.cut);
        if (f.cut)
            clip.clear();
    }
    function rename() {
        if (rows.length > 1 && asAdmin) {
            report("As administrator, rename one thing at a time.");
            return;
        }
        if (rows.length > 1) {
            const here = [];
            for (let i = 0; i < folderModel.count; i++)
                here.push(folderModel.get(i).name);
            many.ask(rows, here, (from, names) => {
                const err = jobs.renameMany(from, names);
                if (err === "")
                    pane.keep = names.map(n => pane.folder + "/" + n);
                return err;
            });
            return;
        }
        if (rows.length !== 1)
            return;
        const it = rows[0];
        names.ask("Rename “" + it.name + "”", "Rename", it.name, name => {
            const err = asAdmin ? sudo("rename", [it.path, name]) : jobs.rename(it.path, name);
            if (err === "")
                selectName(name);
            return err;
        });
    }
    /// Delete: to the trash, or in the trash itself for good (after asking).
    function trash() {
        if (paths.length === 0)
            return;
        const gone = paths;
        if (asAdmin) {
            confirm.ask("Delete for good?", Logic.eraseText(rows.map(i => i.name)) + " As administrator there is no trash.", "Delete",
                        () => sudo("delete", gone));
            return;
        }
        // A network folder has no trash of its own, so there Delete asks and deletes.
        if (!inTrash && App.fs.isSlow(pane.folder)) {
            confirm.ask("Delete for good?", Logic.eraseText(rows.map(i => i.name)) + " A network folder has no trash.", "Delete",
                        () => report(jobs.removeForGood(gone)));
            return;
        }
        if (!inTrash && host.manager && App.config.confirm_trash === "true") {
            confirm.ask("Move to the trash?", Logic.trashText(rows.map(i => i.name)), "Move to trash", () => report(jobs.trash(gone)));
            return;
        }
        if (!inTrash) {
            report(jobs.trash(paths));
            return;
        }
        confirm.ask("Delete for good?", Logic.eraseText(rows.map(i => i.name)), "Delete", () => report(jobs.erase(gone)));
    }
    /// Properties of what is selected, or of this folder when nothing is.
    function properties() {
        if (rows.length > 0)
            props.show(rows);
        else if (pane && !pane.listed)
            props.show([App.props.info(pane.folder)]);
    }
    function propertiesOf(path) { props.show([App.props.info(path)]); }
    function restore() {
        if (paths.length > 0)
            report(jobs.restore(paths));
    }
    function emptyTrash() {
        confirm.ask("Empty the trash?", "Everything in the trash will be deleted for good. This can't be undone.",
                    "Empty trash", () => report(jobs.emptyTrash()));
    }
    function newFolder(thenOpen) {
        names.ask("New folder", "Make folder", "", name => {
            const err = asAdmin ? sudo("folder", [pane.folder, name]) : jobs.newFolder(pane.folder, name);
            if (err === "" && thenOpen)
                pane.go(pane.folder + "/" + name);
            else if (err === "")
                selectName(name);
            return err;
        });
    }
    /// An empty file, or a copy of the template `from` ({name, path}).
    function newFile(from) {
        names.ask(from ? "New “" + from.name + "”" : "New file", "Make file", from ? from.name : "", name => {
            const err = asAdmin ? sudo("file", [pane.folder, name]) : jobs.newFile(pane.folder, name, from ? from.path : "");
            if (err === "")
                selectName(name);
            return err;
        });
    }
    /// With two folders side by side: what is picked goes to the other one.
    function toOther(move) {
        if (paths.length > 0 && host.other)
            jobs.transfer(paths, host.other.folder, move);
    }
    /// Each archive picked is unpacked into this folder; what is picked goes into a new archive.
    function extract() { jobs.extract(paths.filter(p => jobs.unpacks(p)), pane.folder); }
    function compress(name) { jobs.pack(paths, pane.folder, name); }
    function copyPath() { clip.copyText((paths.length > 0 ? paths : [pane.folder]).join("\n")); }
    function bookmark() {
        const dirs = rows.filter(i => i.isDir).map(i => i.path);
        report(ops.bookmark(dirs.length === 1 ? dirs[0] : pane.folder));
    }
    function terminalHere(folder) {
        if (!App.opener.openTerminal(folder))
            report("Couldn't open a terminal. Install one, or choose one in uQ Settings › Default apps.");
    }
    function selectAll() { pane.selectAll(); }
    function undo() { report(jobs.undo()); }

    Connections {
        target: acts.jobs
        function onFinished(error, folder, note) { acts.report(error); }
    }
    Connections {
        target: App.admin
        function onFinished(error, folder) { acts.report(error); }
    }

    NamePopup { id: names }
    RenamePopup { id: many }
    ConfirmPopup { id: confirm }
    PropsPopup { id: props }
    UqMenu {
        id: trashMenu
        UqMenuItem { text: "Restore"; enabled: acts.rows.length > 0; onTriggered: acts.restore() }
        UqMenuItem { text: "Copy"; keys: "Ctrl+C"; enabled: acts.rows.length > 0; onTriggered: acts.copy(false) }
        MenuSeparator {}
        UqMenuItem { text: "Delete for good…"; keys: "Delete"; enabled: acts.rows.length > 0; onTriggered: acts.trash() }
        UqMenuItem { text: "Empty trash…"; enabled: !!acts.folderModel && acts.folderModel.count > 0; onTriggered: acts.emptyTrash() }
        MenuSeparator {}
        UqMenuItem { text: "Select all"; keys: "Ctrl+A"; onTriggered: acts.selectAll() }
        UqMenuItem { text: "Properties"; keys: "Alt+Enter"; enabled: acts.rows.length > 0; onTriggered: acts.properties() }
    }
    ConflictPopup {}

    UqMenu {
        id: menu
        readonly property bool one: acts.rows.length === 1
        readonly property bool any: acts.rows.length > 0
        /// Split view, and the other side is a folder (not Recent or the trash).
        readonly property bool archives: !!acts.host.manager && any && acts.rows.every(i => !i.isDir && acts.jobs.unpacks(i.path))
        readonly property bool toOther: !!acts.host.manager && !!acts.host.other && !acts.host.other.listed
        UqMenuItem { text: menu.one && acts.rows[0].isDir ? "Open folder" : acts.host.openLabel; enabled: menu.one; onTriggered: acts.pane.activateRow(acts.pane.selectedRows()[0]) }
        UqMenuItem {
            text: acts.host.manager ? "Open in new tab" : "Open in default app"
            enabled: menu.one && (!acts.host.manager || acts.rows[0].isDir)
            onTriggered: acts.host.manager ? acts.host.openTab(acts.paths[0], "") : acts.openExternally()
        }
        AppsMenu {
            id: openWith
            property string mime
            title: "Open with"
            label: (e, index) => e.name + (index === 0 ? " (default)" : "")
            onPicked: e => acts.started(App.opener.openWith(e.id, acts.paths), e.name)
            // Below the apps: which of them opens this kind of file from now on.
            AppsMenu {
                id: always
                title: "Always open with"
                ticked: 0
                onPicked: e => {
                    if (!App.opener.setDefault(openWith.mime, e.id))
                        acts.report("Couldn't make “" + e.name + "” the default app.");
                }
            }
        }
        AppsMenu {
            id: actions
            property var targets: []
            title: "Actions"
            label: e => e.submenu === "" ? e.name : e.submenu + " › " + e.name
            onPicked: e => acts.started(App.opener.runAction(e.file, e.id, actions.targets), e.name)
        }
        UqMenuItem { text: "Extract here"; visible: menu.archives; height: visible ? implicitHeight : 0; enabled: visible && acts.mine; onTriggered: acts.extract() }
        // One entry per kind of archive, each already named after what is picked.
        AppsMenu {
            id: packs
            title: "Compress"
            onPicked: e => acts.compress(e.name)
        }
        UqMenuItem {
            text: "Open terminal here"
            keys: "Shift+F4"
            visible: !!acts.host.manager
            height: visible ? implicitHeight : 0
            enabled: visible && !!acts.pane && !acts.pane.listed
            onTriggered: acts.terminalHere(menu.one && acts.rows[0].isDir ? acts.paths[0] : acts.pane.folder)
        }
        MenuSeparator {}
        UqMenuItem {
            text: acts.jobs.undoLabel === "" ? "Undo" : "Undo " + acts.jobs.undoLabel.charAt(0).toLowerCase() + acts.jobs.undoLabel.slice(1)
            keys: "Ctrl+Z"
            enabled: acts.jobs.undoLabel !== ""
            onTriggered: acts.undo()
        }
        UqMenuItem { text: "Cut"; keys: "Ctrl+X"; enabled: menu.any && acts.mine; onTriggered: acts.copy(true) }
        UqMenuItem { text: "Copy"; keys: "Ctrl+C"; enabled: menu.any; onTriggered: acts.copy(false) }
        UqMenuItem { text: "Paste"; keys: "Ctrl+V"; enabled: acts.clip.hasFiles && acts.canChange; onTriggered: acts.paste() }
        UqMenuItem { text: "Copy path"; onTriggered: acts.copyPath() }
        UqMenuItem { text: "Copy to other side"; visible: menu.toOther; height: visible ? implicitHeight : 0; enabled: visible && menu.any; onTriggered: acts.toOther(false) }
        UqMenuItem { text: "Move to other side"; visible: menu.toOther; height: visible ? implicitHeight : 0; enabled: visible && menu.any && acts.mine; onTriggered: acts.toOther(true) }
        // A hidden entry is switched off too, or the arrow keys would still stop on it.
        MenuSeparator {}
        UqMenuItem { text: "Rename…"; keys: "F2"; enabled: menu.any && acts.canChange; onTriggered: acts.rename() }
        UqMenuItem { text: acts.asAdmin ? "Delete…" : "Move to trash"; keys: "Delete"; enabled: menu.any && acts.canChange; onTriggered: acts.trash() }
        MenuSeparator {}
        UqMenuItem { text: "New folder…"; keys: "Ctrl+Shift+N"; enabled: acts.canChange; onTriggered: acts.newFolder(false) }
        UqMenuItem { text: "New file…"; enabled: acts.canChange; onTriggered: acts.newFile(null) }
        // The files in the Templates folder: a new file starts as a copy of one.
        AppsMenu {
            id: templates
            title: "New from template"
            onPicked: e => acts.newFile(e)
        }
        UqMenuItem { text: "Select all"; keys: "Ctrl+A"; onTriggered: acts.selectAll() }
        UqMenuItem { text: "Add to bookmarks"; keys: "Ctrl+D"; onTriggered: acts.bookmark() }
        UqMenuItem {
            text: "Show hidden files"
            keys: "Ctrl+H"
            checkable: true
            checked: App.config.show_hidden === "true"
            onTriggered: App.setConfig("show_hidden", checked ? "true" : "false")
        }
        UqMenuItem { text: "Properties"; keys: "Alt+Enter"; visible: !!acts.host.manager; height: visible ? implicitHeight : 0; enabled: visible; onTriggered: acts.properties() }
    }

    // Window-wide keys. A focused text field takes Ctrl+C/X/V/A and Delete first.
    Shortcut { sequences: [StandardKey.Copy]; onActivated: acts.copy(false) }
    Shortcut { sequences: [StandardKey.Cut]; enabled: acts.mine; onActivated: acts.copy(true) }
    Shortcut { sequences: [StandardKey.Paste]; enabled: acts.canChange; onActivated: acts.paste() }
    Shortcut { sequences: [StandardKey.SelectAll]; onActivated: acts.selectAll() }
    Shortcut { sequences: [StandardKey.Undo]; enabled: acts.jobs.undoLabel !== ""; onActivated: acts.undo() }
    Shortcut { sequence: "F2"; enabled: acts.canChange && !acts.pane.listed; onActivated: acts.rename() }
    Shortcut { sequences: [StandardKey.Delete]; enabled: acts.canChange || acts.inTrash; onActivated: acts.trash() }
    Shortcut { sequence: "Ctrl+D"; onActivated: acts.bookmark() }
    Shortcut { sequence: "Ctrl+Shift+N"; enabled: acts.canChange; onActivated: acts.newFolder(acts.host.saving || acts.host.pickFolder) }
    Shortcut { sequences: ["Alt+Return", "Alt+Enter"]; enabled: !!acts.host.manager; onActivated: acts.properties() }
    Shortcut { sequence: "Shift+F4"; enabled: !!acts.host.manager && !!acts.pane && !acts.pane.listed; onActivated: acts.terminalHere(acts.pane.folder) }
    Shortcut { sequences: ["Menu", "Shift+F10"]; onActivated: acts.openMenu() }
}
