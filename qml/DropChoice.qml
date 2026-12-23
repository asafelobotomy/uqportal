import QtQuick
import QtQuick.Controls
import UqPortal
import "work.js" as Work

// Where dragged files land in the file manager: moved within a drive and copied across drives,
// unless a key says otherwise (Ctrl copies, Shift moves, Ctrl+Shift links). A drag with the
// right button asks, with Move here, Copy here and Link here. Everything goes through App.jobs.
Item {
    id: drops
    required property var win
    property var paths: []
    property string target

    /// `copy` and `link`: what the drag itself proposed (the keys, where the desktop passes them on).
    function land(paths, target, copy, link) {
        if (target.indexOf("recent:") === 0 || target.indexOf("changed:") === 0 || target === "starred:" || target.indexOf("archive:") === 0 || paths.length === 0)
            return false;
        if (target === "trash:") {
            win.problem = App.jobs.trash(paths);
            return true;
        }
        const held = App.clipboard.heldKeys();
        const act = Work.dropAction(App.clipboard.dragAsks, copy || link || held.ctrl, link || held.shift, win.fs.sameDrive(paths[0], target));
        drops.paths = paths;
        drops.target = target;
        if (act === "ask")
            Qt.callLater(menu.popup); // once the drag has ended
        else
            run(act);
        return true;
    }
    function run(act) {
        if (act === "link")
            win.problem = App.jobs.link(paths, target);
        else
            App.jobs.transfer(paths, target, act === "move");
    }
    UqMenu {
        id: menu
        objectName: "dropMenu"
        UqMenuItem { text: "Move here"; keys: "Shift"; onTriggered: drops.run("move") }
        UqMenuItem { text: "Copy here"; keys: "Ctrl"; onTriggered: drops.run("copy") }
        UqMenuItem { text: "Link here"; keys: "Ctrl+Shift"; onTriggered: drops.run("link") }
        MenuSeparator {}
        UqMenuItem { text: "Cancel"; keys: "Esc" }
    }
}
