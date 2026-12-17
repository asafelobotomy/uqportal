import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// Properties › Access: who may read and change it (you, its group, everyone else), and for a
// file of yours whether it can run as a program. Only what is yours can be changed.
ColumnLayout {
    id: page
    required property var info
    required property string path
    /// Tells the window to read the facts again, with a problem ("" when it worked).
    signal changed(string problem)
    readonly property int perms: info.perms || 0
    readonly property bool dir: !!info.isDir
    spacing: Theme.gap

    component Box: CheckBox {
        property string who
        property string what
        property int bit
        enabled: !!page.info.canChange
        checked: (page.perms & bit) !== 0
        font.family: Theme.fontUi
        palette.windowText: Theme.text
        Accessible.name: (who === "owner" ? "You" : who === "group" ? "Group" : "Everyone else") + ": " + text
        onToggled: page.changed(App.props.setAccess(page.path, who, what, checked))
    }

    Txt {
        Layout.fillWidth: true
        text: page.info.access || ""
        wrapMode: Text.Wrap
    }
    GridLayout {
        columns: 3
        columnSpacing: Theme.gapOut
        rowSpacing: 0
        Txt { text: "You (" + (page.info.owner || "?") + ")"; muted: true; Layout.preferredWidth: 160 }
        Box { who: "owner"; what: "read"; bit: 0x4000; text: page.dir ? "Look inside" : "Read" }
        Box { who: "owner"; what: "write"; bit: 0x2000; text: "Change" }
        Txt { text: "Group (" + (page.info.group || "?") + ")"; muted: true }
        Box { who: "group"; what: "read"; bit: 0x0040; text: page.dir ? "Look inside" : "Read" }
        Box { who: "group"; what: "write"; bit: 0x0020; text: "Change" }
        Txt { text: "Everyone else"; muted: true }
        Box { who: "other"; what: "read"; bit: 0x0004; text: page.dir ? "Look inside" : "Read" }
        Box { who: "other"; what: "write"; bit: 0x0002; text: "Change" }
    }
    CheckBox {
        visible: !!page.info.canRun
        text: "Can run as a program"
        checked: !!page.info.executable
        font.family: Theme.fontUi
        palette.windowText: Theme.text
        onToggled: page.changed(App.props.setExecutable(page.path, checked))
    }
    Txt {
        Layout.fillWidth: true
        text: (page.info.permsText ? page.info.permsText + " · " : "") + (page.info.canChange ? "Yours, so you can change these." : "Only its owner can change these.")
        muted: true
        small: true
        wrapMode: Text.Wrap
    }
}
