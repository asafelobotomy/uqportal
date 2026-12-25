import QtQuick
import QtQuick.Controls
import UqPortal

// The right-click menu of a place in the side list that isn't a drive: open it here or in a new
// tab, and for a bookmark rename it, move it up or down, or take it out. The bookmarks file is
// GTK's, so the change shows in Dolphin, Nautilus and Thunar too.
UqMenu {
    id: menu
    property var place: ({})
    property bool tabs: false
    readonly property bool mark: !!place.bookmark
    signal opening(var place)
    /// Hiding places from the side list: whether this one is hidden, and how many are.
    property bool isHidden: false
    property int hiddenCount: 0
    property bool showingHidden: false
    signal hiding(var place, bool hide)
    signal showingAll(bool on)
    /// The Trash's own entry, there while something is in it.
    readonly property bool trash: place.path === "trash:"
    signal emptying()
    signal openingTab(string path)
    signal said(string text, bool error)

    function show(p) {
        place = p;
        popup();
    }
    function tell(why) {
        if (why !== "")
            menu.said(why, true);
    }

    UqMenuItem { text: "Open"; onTriggered: menu.opening(menu.place) }
    UqMenuItem {
        text: "Open in new tab"
        visible: menu.tabs && !!menu.place.path && menu.place.path !== "recent:"
        height: visible ? implicitHeight : 0
        onTriggered: menu.openingTab(menu.place.path)
    }
    MenuSeparator { visible: menu.trash; height: visible ? implicitHeight : 0 }
    UqMenuItem {
        objectName: "emptyTrash"
        text: "Empty trash…"
        visible: menu.trash
        height: visible ? implicitHeight : 0
        enabled: menu.trash && menu.place.icon === "user-trash-full"
        onTriggered: menu.emptying()
    }
    MenuSeparator { visible: menu.mark; height: visible ? implicitHeight : 0 }
    UqMenuItem {
        text: "Rename bookmark…"
        visible: menu.mark
        height: visible ? implicitHeight : 0
        onTriggered: names.ask("Rename bookmark", "Rename", menu.place.name, label => App.ops.renameBookmark(menu.place.path, label))
    }
    UqMenuItem { text: "Move up"; visible: menu.mark; height: visible ? implicitHeight : 0; onTriggered: menu.tell(App.ops.moveBookmark(menu.place.path, -1)) }
    UqMenuItem { text: "Move down"; visible: menu.mark; height: visible ? implicitHeight : 0; onTriggered: menu.tell(App.ops.moveBookmark(menu.place.path, 1)) }
    UqMenuItem { text: "Remove bookmark"; visible: menu.mark; height: visible ? implicitHeight : 0; onTriggered: menu.tell(App.ops.unbookmark(menu.place.path)) }

    MenuSeparator {}
    UqMenuItem { text: menu.isHidden ? "Show in the side list" : "Hide from the side list"; onTriggered: menu.hiding(menu.place, !menu.isHidden) }
    UqMenuItem {
        text: menu.showingHidden ? "Leave out hidden places" : "Show hidden places (" + menu.hiddenCount + ")"
        visible: menu.hiddenCount > 0
        height: visible ? implicitHeight : 0
        onTriggered: menu.showingAll(!menu.showingHidden)
    }

    NamePopup { id: names }
}
