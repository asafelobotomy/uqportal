import QtQuick
import QtQuick.Controls
import UqPortal

// The right-click menu of a drive in the side list: open (or unlock), rename, format, check and
// repair, eject. The work is App.drives'; the side list leaves the drive first when its window is
// in it, so the window itself never keeps it busy.
UqMenu {
    id: menu
    property var drive: ({})
    readonly property var drives: App.drives
    readonly property string repairNeeds: drive.type ? drives.repairNeeds(drive.type) : "?"
    /// Asked before a change that closes the drive: leave it if this window is in it.
    signal leaving(var drive)
    signal opening(var drive)
    /// Hiding places from the side list: whether this one is hidden, and how many are.
    property bool isHidden: false
    property int hiddenCount: 0
    property bool showingHidden: false
    signal hiding(var place, bool hide)
    signal showingAll(bool on)

    function show(place) {
        drive = place;
        popup();
    }

    UqMenuItem { text: menu.drive.locked ? "Unlock…" : "Open"; onTriggered: menu.opening(menu.drive) }
    MenuSeparator {}
    UqMenuItem {
        text: "Rename…"
        enabled: !menu.drive.locked && !!menu.drive.type && !menu.drive.readOnly
        onTriggered: names.ask("Rename “" + menu.drive.name + "”", "Rename", menu.drive.name.indexOf(" drive") > 0 ? "" : menu.drive.name, label => {
            const why = menu.drives.labelProblem(menu.drive.type, label);
            if (why !== "")
                return why;
            menu.leaving(menu.drive);
            menu.drives.rename(menu.drive.id, label);
            return "";
        })
    }
    UqMenuItem {
        text: menu.repairNeeds === "" || menu.repairNeeds === "?" || menu.drive.locked ? "Check and repair" : "Check and repair (needs " + menu.repairNeeds + ")"
        enabled: !menu.drive.locked && menu.repairNeeds === ""
        onTriggered: { menu.leaving(menu.drive); menu.drives.repair(menu.drive.id); }
    }
    UqMenuItem {
        text: "Format…"
        onTriggered: format.ask(menu.drive)
    }
    MenuSeparator {}
    UqMenuItem {
        text: menu.drive.removable ? "Eject" : "Unmount"
        enabled: !!menu.drive.mounted || !!menu.drive.removable
        onTriggered: { menu.leaving(menu.drive); menu.drives.eject(menu.drive.id); }
    }

    MenuSeparator {}
    UqMenuItem { text: menu.isHidden ? "Show in the side list" : "Hide from the side list"; onTriggered: menu.hiding(menu.drive, !menu.isHidden) }
    UqMenuItem {
        text: menu.showingHidden ? "Leave out hidden places" : "Show hidden places (" + menu.hiddenCount + ")"
        visible: menu.hiddenCount > 0
        height: visible ? implicitHeight : 0
        onTriggered: menu.showingAll(!menu.showingHidden)
    }

    NamePopup { id: names }
    FormatPopup {
        id: format
        onFormatting: d => menu.leaving(d)
    }
}
