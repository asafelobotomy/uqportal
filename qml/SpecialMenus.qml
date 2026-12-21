import QtQuick
import QtQuick.Controls
import UqPortal
import "logic.js" as Logic

// FileActions' menus for places that aren't plain folders: the trash (Restore, Delete for good,
// Empty trash), the inside of an archive (Extract), with the password an archive asks for before
// it can even be listed, and Recent locations with nothing picked (Forget them).
Item {
    id: special
    required property var acts
    readonly property alias trashMenu: trashMenu
    readonly property alias archiveMenu: archiveMenu
    readonly property alias recentMenu: recentMenu
    UqMenu {
        id: recentMenu
        UqMenuItem {
            text: "Forget recent locations"
            enabled: !!special.acts.folderModel && special.acts.folderModel.count > 0
            onTriggered: {
                const why = App.fs.forgetRecentFolders();
                if (why !== "")
                    special.acts.report(why);
            }
        }
    }
    Connections {
        target: App.fs
        function onRecentFoldersForgotten() {
            if (special.acts.pane && special.acts.pane.folder === "recent:folders")
                special.acts.folderModel.reload();
        }
    }
    UqMenu {
        id: trashMenu
        UqMenuItem { text: "Restore"; enabled: special.acts.rows.length > 0; onTriggered: special.acts.restore() }
        UqMenuItem { text: "Copy"; keys: "Ctrl+C"; enabled: special.acts.rows.length > 0; onTriggered: special.acts.copy(false) }
        MenuSeparator {}
        UqMenuItem { text: "Delete for good…"; keys: "Delete"; enabled: special.acts.rows.length > 0; onTriggered: special.acts.trash() }
        UqMenuItem { text: "Empty trash…"; enabled: !!special.acts.folderModel && special.acts.folderModel.count > 0; onTriggered: special.acts.emptyTrash() }
        MenuSeparator {}
        UqMenuItem { text: "Select all"; keys: "Ctrl+A"; onTriggered: special.acts.selectAll() }
        UqMenuItem { text: "Properties"; keys: "Alt+Enter"; enabled: special.acts.rows.length > 0; onTriggered: special.acts.properties() }
    }
    // An archive that can't even be listed without its password asks for it when it is shown.
    Connections {
        target: special.acts.folderModel
        function onLoaded() {
            if (!special.acts.inArchive || !special.acts.folderModel.locked || !special.acts.host.manager)
                return;
            const folder = special.acts.pane.folder;
            const archive = Logic.archiveOf(folder);
            special.acts.pass.askArchive(archive.slice(archive.lastIndexOf("/") + 1), special.acts.jobs.triedPassword(archive), pw => {
                special.acts.jobs.unlock(archive, pw);
                if (special.acts.pane.folder === folder)
                    special.acts.folderModel.reload();
            }, null);
        }
    }
    UqMenu {
        id: archiveMenu
        UqMenuItem {
            text: special.acts.rows.length === 1 && special.acts.rows[0].isDir ? "Open folder" : "Open"
            enabled: special.acts.rows.length === 1
            onTriggered: special.acts.pane.activateRow(special.acts.pane.selectedRows()[0])
        }
        MenuSeparator {}
        UqMenuItem { text: "Extract next to the archive"; enabled: special.acts.archiveWritable; onTriggered: special.acts.extractNextTo() }
        UqMenuItem { text: "Extract to…"; onTriggered: special.acts.extractTo() }
        MenuSeparator {}
        UqMenuItem { text: "Select all"; keys: "Ctrl+A"; onTriggered: special.acts.selectAll() }
    }
}
