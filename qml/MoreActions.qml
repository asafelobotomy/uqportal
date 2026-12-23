import QtQml.Models
import QtQuick
import UqPortal
import "logic.js" as Logic
import "extras.js" as Extras

// FileActions' Dolphin-style extras: Copy to… and Move to… (a typed folder, Tab completes),
// Duplicate (a copy beside each), Make a link and Paste as link, Invert selection
// (Ctrl+Shift+A), Select matching… (a pattern such as *.jpg) and the filter bar (Ctrl+I).
// File changes go through App.jobs, so Ctrl+Z takes them back.
Item {
    id: more
    required property var acts
    readonly property var pane: acts.pane
    readonly property var jobs: App.jobs

    /// Asks for a folder, then copies (or moves) what is picked there.
    function copyTo(move) {
        const what = acts.paths;
        if (what.length === 0)
            return;
        const from = pane.folder;
        acts.names.ask(move ? "Move to" : "Copy to", move ? "Move" : "Copy", Logic.tilde(from, App.fs.home) + "/", typed => {
            const to = App.fs.resolve(typed, from);
            if (to === "" || !App.fs.isDir(to))
                return "“" + typed + "” isn't a folder.";
            if (move && to === from)
                return "They are in that folder already.";
            jobs.transfer(what, to, move);
            return "";
        });
    }
    function duplicate() {
        if (acts.paths.length > 0)
            jobs.duplicate(acts.paths);
    }
    /// A link to each picked thing, beside it ("Link to x").
    function linkHere() {
        if (acts.paths.length > 0)
            acts.report(jobs.link(acts.paths, pane.folder));
    }
    /// Links to the copied files, here.
    function pasteLink() {
        const f = App.clipboard.files();
        if (f.paths.length > 0)
            acts.report(jobs.link(f.paths, pane.folder));
    }
    /// A star keeps a file or folder in the Starred place of the side list (App.keeps).
    readonly property bool canStar: acts.paths.length > 0 && !pane.trash && !pane.inArchive
    readonly property bool allStarred: App.keeps.revision >= 0 && canStar && acts.paths.every(p => App.keeps.starred(p))
    function star() {
        const err = App.keeps.star(acts.paths, !allStarred);
        if (err !== "")
            acts.report(err);
    }
    function invert() {
        const s = {};
        for (let r = 0; r < pane.model.count; r++)
            if (!pane.selected[r])
                s[r] = true;
        pane.selected = s;
    }
    /// Picks every name that matches a pattern ("*.jpg", "IMG_2024*"); without * or ?, every name
    /// holding the text.
    function selectMatching() {
        acts.names.ask("Select matching", "Select", "*", typed => {
            const s = Logic.matchingRows(typed, pane.model.count, r => pane.model.get(r).name);
            if (Object.keys(s).length === 0)
                return "Nothing here matches “" + typed + "”.";
            pane.selected = s;
            return "";
        });
    }

    /// Keys for apps' right-click entries (App.opener.actionKeys): each runs its entry on what is
    /// picked, or on the folder when nothing is.
    function keysOf(e) { return App.opener.actionKeys[App.opener.actionKey(e.file, e.id)] || ""; }
    function runKeyed(key) {
        const sel = acts.rows;
        const list = sel.length > 0 ? App.opener.actionsFor(sel.map(i => i.mime), sel.map(i => i.isDir))
            : pane.listed ? [] : App.opener.actionsFor(["inode/directory"], [true]);
        const e = list.find(x => App.opener.actionKey(x.file, x.id) === key);
        if (!e) {
            acts.report("That shortcut's action doesn't apply to " + (sel.length > 0 ? "what is picked." : "this folder."));
            return;
        }
        acts.started(App.opener.runAction(e.file, e.id, sel.length > 0 ? sel.map(i => i.path) : [pane.folder]), e.name);
    }
    function editKeys() { keysPopup.show(App.opener.allActions()); }
    function chooseEntries() { entriesPopup.open(); }
    /// A disc image (.iso, .img) picked in the file manager: the disk service can show it as a drive.
    readonly property bool canOpenImage: !!acts.host.manager && acts.rows.length === 1 && App.drives.available && !pane.listed && !acts.inArchive
                                         && Extras.isDiscImage(acts.rows[0].mime, acts.rows[0].name)
    function otherApp(mime) { appPick.show(acts.paths, mime, acts.rows[0].name); }
    AppPick {
        id: appPick
        onOpened_: (ok, name) => acts.started(ok, name)
    }
    MenuChoice { id: entriesPopup }
    function bookmark() {
        if (acts.inArchive)
            return;
        const dirs = acts.rows.filter(i => i.isDir).map(i => i.path);
        acts.report(App.ops.bookmark(dirs.length === 1 ? dirs[0] : pane.folder));
    }
    function terminalHere(folder) {
        if (!App.opener.openTerminal(folder))
            acts.report("Couldn't open a terminal. Install one, or choose one in uQ Settings › Default apps.");
    }
    /// One program or script with its run bit set (not in the trash or an archive): Run starts
    /// it in its folder, Run in terminal in a terminal that stays open until Enter.
    readonly property bool canRun: !!acts.host.manager && acts.rows.length === 1 && !!acts.rows[0].runs && !pane.trash && !pane.inArchive
                                   && acts.shows("run")
    function run(inTerminal) {
        if (!App.opener.runFile(acts.paths[0], inTerminal))
            acts.report(inTerminal ? "Couldn't run it in a terminal. Install one, or choose one in uQ Settings › Default apps."
                                   : "“" + acts.rows[0].name + "” couldn't be started.");
        else
            pane.noted("Started “" + acts.rows[0].name + "”.");
    }
    ActionKeysPopup { id: keysPopup }
    Instantiator {
        model: Object.keys(App.opener.actionKeys)
        delegate: Shortcut {
            required property var modelData
            sequence: App.opener.actionKeys[modelData] || ""
            enabled: !!more.acts.host.manager && !!more.pane
            onActivated: more.runKeyed(modelData)
        }
    }

    Shortcut { sequence: "Ctrl+Shift+A"; enabled: !!more.pane; onActivated: more.invert() }
    Shortcut { sequence: "Ctrl+I"; enabled: !!more.pane && !!more.acts.host.manager; onActivated: more.pane.toggleFilter() }
}
