import QtQuick
import UqPortal
import "work.js" as Work

// FileActions' everyday extras: Redo (Ctrl+Shift+Z, Ctrl+Y) for what Undo took back, and Paste
// of a copied picture or text as a new file. Both go through App.jobs, so Ctrl+Z takes them back.
Item {
    id: daily
    required property var acts
    readonly property var jobs: App.jobs
    /// "Redo move of 3 items", or "" when there is nothing to do again.
    readonly property string redoText: jobs.redoLabel === "" ? "" : "Redo " + jobs.redoLabel.charAt(0).toLowerCase() + jobs.redoLabel.slice(1)

    function redo() { acts.report(jobs.redo()); }
    /// The clipboard holds no files: a picture becomes "Pasted picture.png", text "Pasted text.txt".
    function pasteContent() {
        const c = App.clipboard.content();
        if (c.kind && acts.canChange && !acts.asAdmin)
            acts.report(jobs.newFileWith(acts.pane.folder, Work.pastedName(c.kind), c.bytes));
    }
    Shortcut { sequences: ["Ctrl+Shift+Z", "Ctrl+Y"]; enabled: daily.jobs.redoLabel !== ""; onActivated: daily.redo() }
}
