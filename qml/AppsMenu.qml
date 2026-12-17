import QtQml.Models
import QtQuick
import QtQuick.Controls
import UqPortal

// A submenu filled from a list when the right-click menu opens: "Open with" (the apps that open
// the selected files), "Always open with" and "Actions" (apps' own right-click entries).
UqMenu {
    id: sub
    /// [{name, …}] in menu order.
    property var entries: []
    /// The entry that carries a tick, or -1.
    property int ticked: -1
    /// Says what an entry reads as.
    property var label: (e, index) => e.name
    /// The keys an entry runs with ("" for none).
    property var keysOf: e => ""
    signal picked(var entry)

    Instantiator {
        model: sub.entries
        delegate: UqMenuItem {
            required property var modelData
            required property int index
            text: sub.label(modelData, index)
            keys: sub.keysOf(modelData)
            checkable: sub.ticked >= 0
            checked: index === sub.ticked
            current: checked
            onTriggered: sub.picked(modelData)
        }
        onObjectAdded: (index, item) => sub.insertItem(index, item)
        onObjectRemoved: (index, item) => sub.removeItem(item)
    }
}
