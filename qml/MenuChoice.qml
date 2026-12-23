import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "extras.js" as Extras

// Which right-click entries the file manager shows: each entry that can be left out, ticked
// while it shows. Kept in the `menu_hide` setting; an entry's own keys go on working.
Popup {
    id: pop
    readonly property var hidden: Extras.hidden(App.config.menu_hide)

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(420, parent.width - 40)
    modal: true
    focus: true
    padding: Theme.gapOut
    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.color: Qt.alpha(Theme.border, 0.7)
    }
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.bg, 0.5) }
    onOpened: Qt.callLater(() => rows.itemAt(0).forceActiveFocus())

    contentItem: ColumnLayout {
        spacing: 4
        Txt { text: "Right-click menu entries"; font.weight: Font.DemiBold }
        Txt {
            Layout.fillWidth: true
            Layout.bottomMargin: Theme.gap
            text: "Untick what you never use. Open, Cut, Copy, Paste, Rename, the trash and Properties always show."
            muted: true
            small: true
            wrapMode: Text.WordWrap
        }
        Repeater {
            id: rows
            model: Extras.ENTRIES
            Btn {
                required property var modelData
                readonly property bool shown: pop.hidden.indexOf(modelData[0]) < 0
                objectName: "entry-" + modelData[0]
                Layout.fillWidth: true
                implicitHeight: 30
                text: (shown ? "✓  " : "     ") + modelData[1]
                Accessible.name: modelData[1] + (shown ? ", shown" : ", left out")
                onClicked: App.setConfig("menu_hide", Extras.withHidden(App.config.menu_hide, modelData[0], shown))
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.gap
            Item { Layout.fillWidth: true }
            Btn { text: "Close"; primary: true; onClicked: pop.close() }
        }
    }
}
