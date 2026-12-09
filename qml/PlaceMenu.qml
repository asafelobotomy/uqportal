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
    readonly property bool mark: place.section === "bookmarks"
    signal opening(var place)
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
        visible: menu.tabs && menu.place.path !== "recent:"
        onTriggered: menu.openingTab(menu.place.path)
    }
    MenuSeparator { visible: menu.mark }
    UqMenuItem {
        text: "Rename bookmark…"
        visible: menu.mark
        onTriggered: names.ask("Rename bookmark", "Rename", menu.place.name, label => App.ops.renameBookmark(menu.place.path, label))
    }
    UqMenuItem { text: "Move up"; visible: menu.mark; onTriggered: menu.tell(App.ops.moveBookmark(menu.place.path, -1)) }
    UqMenuItem { text: "Move down"; visible: menu.mark; onTriggered: menu.tell(App.ops.moveBookmark(menu.place.path, 1)) }
    UqMenuItem { text: "Remove bookmark"; visible: menu.mark; onTriggered: menu.tell(App.ops.unbookmark(menu.place.path)) }

    NamePopup { id: names }
}
