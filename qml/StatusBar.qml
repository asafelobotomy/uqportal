import QtQuick
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic
import "side.js" as Side

// The file manager's bottom line: how many items the folder holds and how much is picked, with
// the free space on its drive at the right. When something went wrong it says that instead,
// until it is clicked away, with a "Copy to clipboard" button for the whole message.
Rectangle {
    id: bar
    property var pane: null
    property string problem: ""
    /// The folder is the administrator's: changes there ask for the password.
    property bool asAdmin: false
    signal dismissed()
    /// What oysterAV says about the folder (App.scan): how many files it flagged, its last scan.
    readonly property int flagged: pane && App.scan.revision >= 0 ? App.scan.flaggedIn(pane.folder) : 0
    readonly property string scanned: pane && App.scan.revision >= 0 ? App.scan.summary(pane.folder) : ""
    // Asked again when a copy or move ends and when the folder's count changes, not only when
    // the folder does.
    readonly property var cap: pane ? (App.jobs.busy, pane.model.count, App.fs.capacity(pane.folder)) : ({})
    readonly property real used: Side.usedOf(cap)

    implicitHeight: 30
    color: problem !== "" ? Qt.alpha(Theme.error, 0.16) : Theme.surface

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.gapOut
        anchors.rightMargin: Theme.gapOut
        spacing: Theme.gap
        Txt {
            Layout.fillWidth: true
            small: true
            muted: bar.problem === ""
            elide: Text.ElideRight
            Accessible.name: text
            text: bar.problem !== "" ? bar.problem
                : bar.pane ? Logic.statusText(bar.pane.model.count, bar.pane.selectedItems(), bar.pane.model.loading) : ""
        }
        Txt {
            visible: bar.problem === "" && bar.asAdmin
            small: true
            color: Theme.accent
            text: App.admin.working ? "Working as administrator…" : "Administrator's folder: changes ask for the password"
        }
        Txt {
            objectName: "scanFlagged"
            visible: bar.problem === "" && text !== ""
            small: true
            color: Theme.error
            text: Logic.flaggedCount(bar.flagged)
        }
        Txt {
            objectName: "scanState"
            visible: bar.problem === "" && text !== ""
            small: true
            muted: true
            text: bar.scanned
        }
        // The drive's free space and fill, as Dolphin's status bar has them.
        Txt {
            visible: bar.problem === "" && bar.used >= 0
            small: true
            muted: true
            text: Side.freeText(bar.cap, Logic.formatSize)
        }
        Rectangle {
            visible: bar.problem === "" && bar.used >= 0
            Layout.preferredWidth: 90
            Layout.preferredHeight: 6
            radius: 3
            color: Qt.alpha(Theme.border, 0.5)
            Rectangle {
                width: parent.width * Math.max(0, bar.used)
                height: parent.height
                radius: parent.radius
                color: bar.used >= 0.9 ? Theme.error : Theme.accent
            }
        }
        UqCopy {
            id: copy
            objectName: "problemCopy"
            copyText: bar.problem
        }
        Txt {
            visible: bar.problem !== ""
            small: true
            text: "Dismiss"
            color: Theme.accent
            UqTapArea {
                anchors.fill: parent
                anchors.margins: -4
                objectName: "problemDismiss"
                name: "Dismiss the problem"
                onActivated: bar.dismissed()
            }
        }
    }
// uq-nav: Tab reaches Dismiss (a UqTapArea above) and the copy button
    TapHandler {
        // A click on the copy button copies; anywhere else on the line dismisses it.
        enabled: bar.problem !== "" && !copy.hovered && !copy.pressed
        onTapped: bar.dismissed()
    }
}
