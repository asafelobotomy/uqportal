import QtQuick
import QtQuick.Controls
import UqPortal

// The file manager's tabs over time (Manager.qml): the folders closed tabs showed, for Reopen
// closed tab (Ctrl+Shift+T); the tabs a window had when it closed, shown again by the next
// `uqportal` with no folder (`restore_tabs`, kept by manager.cpp in ~/.local/state/uqportal/session,
// the last window to change them wins); and a tab's right-click menu: Duplicate, Move to a new window, Close other tabs,
// Close tab.
Item {
    id: session
    /// The window, its tab model and the Repeater of its tabs' Panes.
    required property var win
    required property ListModel tabs
    required property var panes
    /// Folders of closed tabs, the last one closed first (ten at most).
    property var closed: []

    Timer { id: later; interval: 1500; onTriggered: session.save() }

    function folderOf(i) { return i >= 0 && i < panes.count ? panes.itemAt(i).folder : ""; }
    /// A tab changed: saved a moment later.
    function changed() { later.restart(); }
    function save() {
        later.stop();
        const list = [];
        for (let i = 0; i < panes.count; i++)
            list.push(folderOf(i));
        if (win.files)
            win.files.saveSession({ tabs: list, current: win.current, right: win.split ? win.rightFolder : "" });
    }
    /// The tabs kept from last time, when they are wanted and their folders are still there.
    function restore() {
        if (App.config.restore_tabs === "false" || !win.files)
            return false;
        const kept = win.files.session();
        let list = kept.tabs ? Array.from(kept.tabs) : [];
        const ok = f => typeof f === "string" && (f === "recent:" || f === "recent:folders" || f === "trash:" || f === "changed:today" || f === "changed:yesterday" || f === "starred:"
            || f.charAt(0) === "/" && (App.fs.isSlow(f) || App.fs.isDir(f)));
        list = list.filter(ok);
        if (list.length === 0)
            return false;
        const at = Math.max(0, Math.min(list.length - 1, kept.current || 0));
        for (const f of list)
            tabs.append({ start: f, select: "" });
        win.current = at;
        if (kept.right && ok(kept.right))
            Qt.callLater(win.splitOn, kept.right);
        return true;
    }
    function remember(i) {
        const f = folderOf(i);
        if (f !== "")
            closed = [f].concat(closed).slice(0, 10);
    }
    function reopen() {
        if (closed.length === 0)
            return;
        const f = closed[0];
        closed = closed.slice(1);
        win.openTab(f, "");
    }
    function duplicate(i) {
        tabs.insert(i + 1, { start: folderOf(i), select: "" });
        win.current = i + 1;
    }
    function closeOthers(i) {
        for (let j = tabs.count - 1; j >= 0; j--) {
            if (j !== i) {
                remember(j);
                tabs.remove(j);
            }
        }
        win.current = 0;
        win.sync();
    }
    /// The tab's folder in a window of its own; the tab goes from this one.
    function detach(i) {
        if (tabs.count < 2 || !win.files)
            return;
        if (win.files.openWindow([folderOf(i)]))
            win.closeTab(i, true);
    }
    function openMenu(i) {
        menu.at = i;
        menu.popup();
    }

    UqMenu {
        id: menu
        property int at: 0
        width: 300
        UqMenuItem { text: "New tab"; keys: "Ctrl+T"; onTriggered: session.win.newTab() }
        UqMenuItem { text: "Duplicate tab"; onTriggered: session.duplicate(menu.at) }
        UqMenuItem { text: "Reopen closed tab"; keys: "Ctrl+Shift+T"; enabled: session.closed.length > 0; onTriggered: session.reopen() }
        MenuSeparator {}
        UqMenuItem { text: "Move to a new window"; enabled: session.tabs.count > 1; onTriggered: session.detach(menu.at) }
        UqMenuItem { text: "Close other tabs"; enabled: session.tabs.count > 1; onTriggered: session.closeOthers(menu.at) }
        UqMenuItem { text: "Close tab"; keys: "Ctrl+W"; onTriggered: session.win.closeTab(menu.at) }
    }
}
