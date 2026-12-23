import QtQuick
import UqPortal
import "work.js" as Work

// The list under Back or Forward: the places it can go, nearest first. Also the list of folders
// beside a step of the path bar (PathCrumbs): any [{label, path}].
AppsMenu {
    id: menu
    property string home
    label: e => e.label
    /// Opens on the places of `stack` (Pane's backStack or forwardStack, oldest first).
    function show(stack) { showEntries(Work.historyList(stack, home, 12)); }
    function showEntries(list) {
        entries = list;
        if (list.length > 0)
            open();
    }
}
