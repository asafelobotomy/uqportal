import QtQuick
import UqPortal

// Another app's submenu for a folder (menuprovider.h): GutCheck's Git menu. `here` is the folder
// on show, else one picked folder that is a git repo. The provider answers off the window's
// thread, so the submenu says "Checking…" until it does (answers are kept 20 s). An entry is
// previewed first (PlanPopup); one the provider calls safe (fetch, pull, push) runs straight away
// and the job bar says how it went. Only the first installed provider shows.
AppsMenu {
    id: sub
    required property var acts
    property bool here: false
    readonly property var provider: App.menus.providers.length > 0 ? App.menus.providers[0] : null
    property string folder: ""
    property var sheet: null
    title: provider ? provider.name : ""

    function show(answer) {
        if (!answer || answer.ok === undefined)
            entries = [{ name: "Checking…", wait: true }];
        else if (!answer.ok)
            entries = [{ name: answer.error, wait: true }];
        else
            entries = (answer.state ? [{ name: answer.state, wait: true }] : []).concat(answer.entries);
    }
    /// Called as the right-click menu opens, with what is picked.
    function fill(sel, pane) {
        const fm = !!acts.host.manager && !!provider && !!pane && !pane.listed && !App.fs.isSlow(pane.folder);
        const pick = sel.length === 1 && sel[0].isDir && App.fs.exists(sel[0].path + "/.git") ? sel[0].path : "";
        folder = !fm ? "" : here ? (sel.length === 0 ? pane.folder : "") : pick;
        if (folder === "") {
            entries = [];
            return;
        }
        const kept = App.menus.cached(provider.id, folder);
        show(kept);
        if (kept.ok === undefined)
            App.menus.ask(provider.id, folder);
    }
    onPicked: e => {
        if (e.wait)
            return;
        if (e.kind === "open") {
            if (!App.menus.open(provider.id, folder))
                acts.report("Couldn't start " + provider.name + ".");
            return;
        }
        if (!sheet)
            sheet = planSheet.createObject(acts, { acts: acts });
        sheet.start(provider, folder, e);
    }

    Component { id: planSheet; PlanPopup {} }
    Connections {
        target: App.menus
        function onMenuReady(id, folder, answer) {
            if (sub.provider && id === sub.provider.id && folder === sub.folder)
                sub.show(answer);
        }
    }
}
