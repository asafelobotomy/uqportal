import QtQuick
import QtQuick.Controls

// A repo folder's git state in the file manager's list (Pane.gitDots, from GutCheck): a small dot,
// its meaning on hover and for screen readers. Empty space when state is "", so names line up.
Rectangle {
    id: dot
    property string state: ""
    readonly property var words: ({
            clean: "Git: nothing to commit, push or pull",
            changed: "Git: changes not committed",
            ahead: "Git: commits to push",
            behind: "Git: commits to pull",
            conflict: "Git: in conflict"
        })
    implicitWidth: 8
    implicitHeight: 8
    radius: 4
    color: state === "" ? "transparent" : state === "conflict" ? Theme.error : state === "changed" ? Theme.warning
         : state === "ahead" || state === "behind" ? Theme.accent : Theme.success
    Accessible.role: Accessible.StaticText
    Accessible.name: words[state] || ""
    HoverHandler { id: hover }
    ToolTip.visible: hover.hovered && state !== ""
    ToolTip.text: words[state] || ""
    ToolTip.delay: 500
}
