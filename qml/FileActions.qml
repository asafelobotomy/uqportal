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
                                    && !pane.listed && !inSnapshot && App.admin.available && !App.fs.isSlow(pane.folder)
    /// The folder on show is an earlier version of one (versions.h): nothing in it changes.
    readonly property bool inSnapshot: !!host.manager && !!pane && App.versions.originalOf(pane.folder) !== ""
    readonly property bool canChange: mine || asAdmin
    readonly property bool inTrash: !!pane && pane.trash
    /// Inside an archive (archivefs.h): what is in it is only looked at, not changed.
    readonly property bool inArchive: !!pane && pane.inArchive
    readonly property bool archiveWritable: inArchive && App.fs.isWritableDir(archiveFolder())

    function report(err) { host.problem = err; }
    function sudo(verb, args) {
        App.admin.run(verb, args, pane.folder);
        return "";
    }
    /// Picks `name` once the folder shows it.
    function selectName(name) { pane.keep = [pane.folder + "/" + name]; }
    function openMenu() {
        if (inTrash) {
            special.trashMenu.popup();
            return;
        }
        if (inArchive) {
            special.archiveMenu.popup();
            return;
        }
        if (rows.length === 0 && pane.folder === "recent:folders") {
            special.recentMenu.popup();
            return;
        }
        fillOpens();
        if (rows.length > 0)
            menu.popup();
        else
            folderMenu.popup();
    }
    /// "Open with" and "Actions" for what is selected now (the file manager's menu only); with
    /// nothing selected, Actions are the folder's own.
    function fillOpens() {
        const sel = host.manager ? rows : [];
        openWith.mime = Logic.sharedMime(sel);
        openWith.entries = openWith.mime === "" ? [] : App.opener.appsFor(openWith.mime);
        always.entries = openWith.entries.length > 1 ? openWith.entries : [];
        sendTo.fill(sel, !pane.listed && !inArchive);
        actions.targets = sel.map(i => i.path);
        actions.entries = sel.length === 0 ? [] : App.opener.actionsFor(sel.map(i => i.mime), sel.map(i => i.isDir));
        const here = !!host.manager && !pane.listed;
        folderActions.targets = here ? [pane.folder] : [];
        folderActions.entries = here ? App.opener.actionsFor(["inode/directory"], [true]) : [];
        templates.entries = host.manager && mine ? ops.templates() : [];
        // uQexec: one Windows program or Wine prefix picked, or the folder on show in one.
        const win = host.manager && App.windows.available && !App.fs.isSlow(pane.folder) && !pane.listed;
        windows.entries = win && sel.length === 1 ? App.windows.entriesFor(sel[0].path, sel[0].isDir, false) : [];
        folderWindows.entries = win ? App.windows.entriesFor(pane.folder, true, true) : [];
        gitPicked.fill(sel, pane), gitHere.fill(sel, pane); // GutCheck's Git menu (menuprovider.h)
        const base = Logic.archiveBase(sel);
        packs.entries = mine && base !== "" ? jobs.packFormats().map(f => ({ name: base + "." + f })) : [];
    }
    function started(ok, what) {
        if (!ok)
            report("Couldn't start “" + what + "”.");
    }

    function copy(cut) {
        if (paths.length > 0 && !inArchive)
            clip.copyFiles(paths, cut);
    }
    function paste() {
        const f = clip.files();
        if (f.paths.length === 0)
            return daily.pasteContent();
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
    /// Shift+Delete: for good, after asking, instead of to the trash.
    function deleteForGood() {
        if (paths.length === 0)
            return;
        if (inTrash || asAdmin || App.fs.isSlow(pane.folder)) {
            trash(); // there Delete already deletes for good, after asking
            return;
        }
        const gone = paths;
        confirm.ask("Delete for good?", Logic.eraseText(rows.map(i => i.name)), "Delete", () => report(jobs.removeForGood(gone)));
    }
    /// Properties of what is selected, or of this folder when nothing is.
    function properties() {
        if (inArchive)
            return;
        if (rows.length > 0)
            props.show(rows);
        else if (pane && !pane.listed)
            props.show([App.props.info(pane.folder)]);
    }
    /// Properties › Earlier versions, of the one thing picked or of this folder.
    function earlier() {
        if (rows.length <= 1 && !pane.listed && !inArchive && !App.fs.isSlow(pane.folder))
            props.show(rows.length === 1 ? rows : [App.props.info(pane.folder)], "Earlier versions");
    }
    /// From a snapshot's folder: each thing picked, back to where it was.
    function putBack() {
        const to = App.versions.originalOf(pane.folder);
        if (!App.fs.isDir(to))
            report("“" + to + "” is no longer there. Copy them and paste them where you want them.");
        else
            paths.forEach(p => jobs.putBack(p, to));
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
    /// Whether the right-click entry called `name` shows (MenuChoice.qml, the menu_hide setting).
    function shows(name) { return ("," + (App.config.menu_hide || "") + ",").indexOf("," + name + ",") < 0; }
    function chooseEntries() { more.chooseEntries(); }
    function selectAll() { pane.selectAll(); }
    /// The archive picked, shown as a folder.
    function browse() { pane.go("archive:" + paths[0]); }
    /// What "Extract" takes out of an archive: the things picked in it, else the folder on show
    /// in it (all of it at its top); outside one, each archive picked, whole.
    function extractTargets() {
        if (!inArchive)
            return paths.filter(p => jobs.unpacks(p)).map(p => "archive:" + p);
        return paths.length > 0 ? paths : [pane.folder];
    }
    /// The folder the archive on show is in.
    function archiveFolder() { return App.fs.parentOf(Logic.archiveOf(pane.folder)); }
    function extractNextTo() { jobs.extractPicked(extractTargets(), archiveFolder()); }
    /// Asks where to, then takes them out there (the folder is made when it isn't there).
    function extractTo() {
        const what = extractTargets();
        if (what.length === 0)
            return;
        const from = inArchive ? archiveFolder() : pane.folder;
        // All of one archive goes into a new folder named after it; picked things go in as they are.
        const whole = what.length === 1 && what[0].indexOf("//") < 0;
        const start = Logic.tilde(from, App.fs.home) + (whole ? "/" + Logic.archiveStem(what[0]) : "");
        names.ask("Extract to", "Extract", start, typed => {
            const to = App.fs.resolve(typed, from);
            if (to === "" || App.fs.exists(to) && !App.fs.isDir(to))
                return "“" + typed + "” isn't a folder.";
            if (inArchive)
                jobs.extractPicked(what, to);
            else
                what.forEach(a => jobs.extractPicked([a], to));
            return "";
        });
    }
    /// A file in an archive: taken out to /tmp first, then opened (onUnpackedToOpen).
    property var opening: []
    function openFromArchive(item) {
        opening = opening.concat([item.path]);
        jobs.openFromArchive(item.path);
    }
    function undo() { report(jobs.undo()); }

    Connections {
        target: acts.jobs
        function onFinished(error, folder, note) { acts.report(error); }
        // Jobs serve every window: the file manager's asks.
        function onNeedsPassword(archive, wrong) {
            if (!acts.host.manager)
                return;
            pass.askArchive(archive.slice(archive.lastIndexOf("/") + 1), wrong, pw => acts.jobs.unlock(archive, pw),
                            () => acts.jobs.dropLocked(archive));
        }
        function onUnpackedToOpen(address, path, mime) {
            const i = acts.opening.indexOf(address);
            if (i < 0)
                return;
            acts.opening = acts.opening.filter((a, n) => n !== i);
            if (!App.opener.open([path], mime) && !acts.clip.openExternally(path))
                acts.report("Couldn't open “" + path.slice(path.lastIndexOf("/") + 1) + "”. No app is set to open it.");
        }
    }
    Connections {
        target: App.admin
        function onFinished(error, folder) { acts.report(error); }
    }

    NamePopup { id: names }
    RenamePopup { id: many }
    ConfirmPopup { id: confirm }
    PassPopup { id: pass }
    readonly property alias pass: pass
    readonly property alias names: names
    PropsPopup { id: props; owner: acts.host.manager ? acts : null }
    SpecialMenus { id: special; acts: acts }
    MoreActions { id: more; acts: acts }
    Everyday { id: daily; acts: acts }
    ConflictPopup {}

    // What is right-clicked: the picked items (`menu`), or the folder itself on empty space
    // (`folderMenu`). Only what applies is listed; the picker leaves out what changes or
    // removes files beyond the one being chosen (Cut, Move to trash, Open with).
    UqMenu {
        id: menu
        readonly property bool one: acts.rows.length === 1
        readonly property bool any: acts.rows.length > 0
        readonly property bool fm: !!acts.host.manager
        readonly property bool oneDir: one && acts.rows[0].isDir
        readonly property bool archives: fm && any && acts.rows.every(i => !i.isDir && acts.jobs.unpacks(i.path))
        /// Split view, and the other side is a folder (not Recent or the trash).
        readonly property bool toOther: fm && !!acts.host.other && !acts.host.other.listed
        UqMenuItem { text: menu.oneDir ? "Open folder" : acts.host.openLabel; enabled: menu.one; onTriggered: acts.pane.activateRow(acts.pane.selectedRows()[0]) }
        UqMenuItem { text: "Open in new tab"; visible: menu.fm && menu.oneDir; height: visible ? implicitHeight : 0; enabled: visible; onTriggered: acts.host.openTab(acts.paths[0], "") }
        AppsMenu {
            id: openWith
            property string mime
            title: "Open with"
            readonly property bool keep: mime !== "" && acts.rows.length > 0 && !acts.rows[0].isDir && !acts.inArchive && !acts.pane.trash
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
            UqMenuItem { text: "Other app…"; visible: openWith.keep; height: visible ? implicitHeight : 0; onTriggered: more.otherApp(openWith.mime) }
        }
        AppsMenu {
            id: actions
            property var targets: []
            title: "Actions"
            label: e => e.submenu === "" ? e.name : e.submenu + " › " + e.name
            keysOf: more.keysOf
            onPicked: e => acts.started(App.opener.runAction(e.file, e.id, actions.targets), e.name)
        }
        UqMenuItem { text: "Open as a drive"; visible: more.canOpenImage; height: visible ? implicitHeight : 0; enabled: visible; onTriggered: App.drives.openImage(acts.paths[0]) }
        WindowsMenu { id: windows; acts: acts; reports: true }
        ProviderMenu { id: gitPicked; acts: acts }
        UqMenuItem { text: "Show what's inside"; visible: menu.archives && menu.one; height: visible ? implicitHeight : 0; enabled: visible; onTriggered: acts.browse() }
        UqMenuItem { text: "Extract here"; visible: menu.archives; height: visible ? implicitHeight : 0; enabled: visible && acts.mine; onTriggered: acts.extract() }
        UqMenuItem { text: "Extract to…"; visible: menu.archives; height: visible ? implicitHeight : 0; enabled: visible; onTriggered: acts.extractTo() }
        // One entry per kind of archive, each already named after what is picked.
        AppsMenu {
            id: packs
            title: "Compress"
            onPicked: e => acts.compress(e.name)
        }
        SendMenu { id: sendTo; acts: acts }
        UqMenuItem { text: "Run"; visible: more.canRun; height: visible ? implicitHeight : 0; enabled: visible; onTriggered: more.run(false) }
        UqMenuItem { text: "Run in terminal"; visible: more.canRun; height: visible ? implicitHeight : 0; enabled: visible; onTriggered: more.run(true) }
        UqMenuItem { text: "Open terminal here"; keys: "Shift+F4"; visible: menu.fm && menu.oneDir && acts.shows("terminal"); height: visible ? implicitHeight : 0; enabled: visible; onTriggered: more.terminalHere(acts.paths[0]) }
        UqMenuItem { text: "Put back where it was"; visible: menu.any && acts.inSnapshot; height: visible ? implicitHeight : 0; enabled: visible; onTriggered: acts.putBack() }
        MenuSeparator {}
        UqMenuItem { text: "Cut"; keys: "Ctrl+X"; visible: menu.fm; height: visible ? implicitHeight : 0; enabled: visible && acts.mine; onTriggered: acts.copy(true) }
        UqMenuItem { text: "Copy"; keys: "Ctrl+C"; onTriggered: acts.copy(false) }
        UqMenuItem { text: "Copy path"; visible: acts.shows("copy_path"); height: visible ? implicitHeight : 0; onTriggered: acts.copyPath() }
        UqMenuItem { text: "Copy to…"; visible: menu.fm && acts.shows("copy_to"); height: visible ? implicitHeight : 0; enabled: visible; onTriggered: more.copyTo(false) }
        UqMenuItem { text: "Move to…"; visible: menu.fm && acts.shows("copy_to"); height: visible ? implicitHeight : 0; enabled: visible && acts.mine; onTriggered: more.copyTo(true) }
        UqMenuItem { text: "Duplicate"; visible: menu.fm && acts.shows("duplicate"); height: visible ? implicitHeight : 0; enabled: visible && acts.mine; onTriggered: more.duplicate() }
        UqMenuItem { text: "Make a link"; visible: menu.fm && acts.shows("link"); height: visible ? implicitHeight : 0; enabled: visible && acts.mine; onTriggered: more.linkHere() }
        UqMenuItem { text: "Copy to other side"; visible: menu.toOther; height: visible ? implicitHeight : 0; enabled: visible; onTriggered: acts.toOther(false) }
        UqMenuItem { text: "Move to other side"; visible: menu.toOther; height: visible ? implicitHeight : 0; enabled: visible && acts.mine; onTriggered: acts.toOther(true) }
        MenuSeparator {}
        UqMenuItem { text: menu.one ? "Rename…" : "Rename " + acts.rows.length + "…"; keys: "F2"; enabled: acts.canChange; onTriggered: acts.rename() }
        UqMenuItem { text: acts.asAdmin ? "Delete…" : "Move to trash"; keys: "Delete"; visible: menu.fm; height: visible ? implicitHeight : 0; enabled: visible && acts.canChange; onTriggered: acts.trash() }
        UqMenuItem { text: "Invert selection"; keys: "Ctrl+Shift+A"; visible: acts.shows("invert"); height: visible ? implicitHeight : 0; onTriggered: more.invert() }
        UqMenuItem { text: "Add to bookmarks"; keys: "Ctrl+D"; visible: menu.oneDir && acts.shows("bookmark"); height: visible ? implicitHeight : 0; enabled: visible; onTriggered: more.bookmark() }
        UqMenuItem { text: more.allStarred ? "Remove star" : "Star"; visible: acts.shows("star"); height: visible ? implicitHeight : 0; enabled: more.canStar; onTriggered: more.star() }
        UqMenuItem { text: "Earlier versions…"; keys: "Ctrl+E"; visible: menu.fm && menu.one && !acts.inSnapshot && !acts.pane.listed && acts.shows("versions"); height: visible ? implicitHeight : 0; enabled: visible; onTriggered: acts.earlier() }
        UqMenuItem { text: "Properties"; keys: "Alt+Enter"; visible: menu.fm; height: visible ? implicitHeight : 0; enabled: visible; onTriggered: acts.properties() }
    }
    UqMenu {
        id: folderMenu
        readonly property bool fm: !!acts.host.manager
        UqMenuItem { text: "New folder…"; keys: "Ctrl+Shift+N"; enabled: acts.canChange; onTriggered: acts.newFolder(false) }
        UqMenuItem { text: "New file…"; enabled: acts.canChange; onTriggered: acts.newFile(null) }
        // The files in the Templates folder: a new file starts as a copy of one.
        AppsMenu {
            id: templates
            title: "New from template"
            onPicked: e => acts.newFile(e)
        }
        UqMenuItem { text: "Paste"; keys: "Ctrl+V"; enabled: (acts.clip.hasFiles || acts.clip.hasContent) && acts.canChange; onTriggered: acts.paste() }
        UqMenuItem { text: "Paste as link"; visible: folderMenu.fm && acts.shows("link"); height: visible ? implicitHeight : 0; enabled: visible && acts.clip.hasFiles && acts.mine; onTriggered: more.pasteLink() }
        UqMenuItem {
            text: acts.jobs.undoLabel === "" ? "Undo" : "Undo " + acts.jobs.undoLabel.charAt(0).toLowerCase() + acts.jobs.undoLabel.slice(1)
            keys: "Ctrl+Z"
            visible: acts.jobs.undoLabel !== ""
            height: visible ? implicitHeight : 0
            enabled: visible
            onTriggered: acts.undo()
        }
        UqMenuItem { text: daily.redoText; keys: "Ctrl+Shift+Z"; visible: text !== ""; height: visible ? implicitHeight : 0; enabled: visible; onTriggered: daily.redo() }
        MenuSeparator {}
        // The folder's own right-click entries (kyko's "Open in kyko", oysterAV's scan).
        AppsMenu {
            id: folderActions
            property var targets: []
            title: "Actions"
            label: e => e.submenu === "" ? e.name : e.submenu + " › " + e.name
            keysOf: more.keysOf
            onPicked: e => acts.started(App.opener.runAction(e.file, e.id, folderActions.targets), e.name)
        }
        WindowsMenu { id: folderWindows; acts: acts }
        ProviderMenu { id: gitHere; acts: acts; here: true }
        UqMenuItem { text: "Open terminal here"; keys: "Shift+F4"; visible: folderMenu.fm && acts.shows("terminal"); height: visible ? implicitHeight : 0; enabled: visible && !!acts.pane && !acts.pane.listed; onTriggered: more.terminalHere(acts.pane.folder) }
        UqMenuItem { text: "Copy path"; visible: acts.shows("copy_path"); height: visible ? implicitHeight : 0; onTriggered: acts.copyPath() }
        UqMenuItem { text: "Add to bookmarks"; keys: "Ctrl+D"; visible: acts.shows("bookmark"); height: visible ? implicitHeight : 0; enabled: !!acts.pane && !acts.pane.listed; onTriggered: more.bookmark() }
        UqMenuItem { text: "Select all"; keys: "Ctrl+A"; onTriggered: acts.selectAll() }
        UqMenuItem { text: "Select matching…"; visible: acts.shows("select_matching"); height: visible ? implicitHeight : 0; onTriggered: more.selectMatching() }
        UqMenuItem { text: "Shortcuts for actions…"; visible: folderMenu.fm; height: visible ? implicitHeight : 0; enabled: visible; onTriggered: more.editKeys() }
        UqMenuItem { text: "Choose menu entries…"; visible: folderMenu.fm; height: visible ? implicitHeight : 0; enabled: visible; onTriggered: more.chooseEntries() }
        UqMenuItem { text: "Filter names…"; keys: "Ctrl+I"; visible: folderMenu.fm && acts.shows("filter"); height: visible ? implicitHeight : 0; enabled: visible; onTriggered: acts.pane.toggleFilter() }
        UqMenuItem { text: "Earlier versions…"; keys: "Ctrl+E"; visible: folderMenu.fm && !acts.inSnapshot && !!acts.pane && !acts.pane.listed && acts.shows("versions"); height: visible ? implicitHeight : 0; enabled: visible; onTriggered: acts.earlier() }
        UqMenuItem { text: "Properties"; keys: "Alt+Enter"; visible: folderMenu.fm; height: visible ? implicitHeight : 0; enabled: visible && !!acts.pane && !acts.pane.listed; onTriggered: acts.properties() }
    }

    // Window-wide keys. A focused text field takes Ctrl+C/X/V/A and Delete first.
    Shortcut { sequences: [StandardKey.Copy]; onActivated: acts.copy(false) }
    // In the picker nothing is cut or thrown away: it is for choosing a file. Not StandardKey.Cut:
    // on Linux it also holds Shift+Del, which deletes for good here (as in Dolphin).
    Shortcut { sequences: ["Ctrl+X"]; enabled: acts.mine && !!acts.host.manager; onActivated: acts.copy(true) }
    Shortcut { sequences: [StandardKey.Paste]; enabled: acts.canChange; onActivated: acts.paste() }
    Shortcut { sequences: [StandardKey.SelectAll]; onActivated: acts.selectAll() }
    Shortcut { sequences: [StandardKey.Undo]; enabled: acts.jobs.undoLabel !== ""; onActivated: acts.undo() }
    Shortcut { sequence: "F2"; enabled: acts.canChange && !acts.pane.listed; onActivated: acts.rename() }
    Shortcut { sequences: [StandardKey.Delete]; enabled: !!acts.host.manager && (acts.canChange || acts.inTrash); onActivated: acts.trash() }
    Shortcut { sequence: "Shift+Del"; enabled: !!acts.host.manager && (acts.canChange || acts.inTrash); onActivated: acts.deleteForGood() }
    // Qt (6.12 under X11, at least) reports Ctrl+D here as ambiguous with no other Ctrl+D in the app,
    // so both signals add the bookmark; adding one twice changes nothing.
    Shortcut {
        sequence: "Ctrl+D"
        onActivated: more.bookmark()
        onActivatedAmbiguously: more.bookmark()
    }
    Shortcut { sequence: "Ctrl+Shift+N"; enabled: acts.canChange; onActivated: acts.newFolder(acts.host.saving || acts.host.pickFolder) }
    Shortcut { sequences: ["Alt+Return", "Alt+Enter"]; enabled: !!acts.host.manager; onActivated: acts.properties() }
    Shortcut { sequence: "Ctrl+E"; enabled: !!acts.host.manager && !!acts.pane && !acts.inSnapshot; onActivated: acts.earlier() }
    Shortcut { sequence: "Shift+F4"; enabled: !!acts.host.manager && !!acts.pane && !acts.pane.listed; onActivated: more.terminalHere(acts.pane.folder) }
    Shortcut { sequences: ["Menu", "Shift+F10"]; onActivated: acts.openMenu() }
}
