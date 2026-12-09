import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// A menu entry in the theme: a tick when checked, the text, and its key on the right. It marks
// a choice as uQ does (UqPick): the entry under the pointer or the keyboard is seen through, the
// one of several that is in effect (`current`: List or Grid, the sort order) is solid.
MenuItem {
    id: item
    property string keys
    property bool current: false

    // Wide enough for its text ("Undo move to trash “a long name”"), within reason.
    implicitWidth: Math.min(440, Math.max(260, contentItem.implicitWidth + leftPadding + rightPadding))
    implicitHeight: 32
    leftPadding: 10
    rightPadding: 12
    indicator: null
    arrow: null
    background: UqPick {
        id: pick
        selected: item.current
        hovered: item.highlighted
        usable: item.enabled
    }
    contentItem: RowLayout {
        spacing: 8
        opacity: item.enabled ? 1 : 0.45
        Txt {
            Layout.preferredWidth: 14
            text: item.checkable && item.checked ? "✓" : ""
            color: item.current ? pick.ink : Theme.accent
        }
        Txt { Layout.fillWidth: true; text: item.text; color: pick.ink; elide: Text.ElideMiddle }
        Txt { text: item.keys; small: true; color: pick.inkMuted }
    }
}
