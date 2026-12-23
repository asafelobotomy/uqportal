import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// A copy or move met a name that is already in the folder (App.jobs.conflict): Replace (the old
// one goes to the trash), Keep both ("x (copy).txt"), Skip, or for two folders Merge, for this one or for the rest of
// the job. Esc stops the job. Nothing is ever replaced without this question.
Popup {
    id: pop
    readonly property var jobs: App.jobs
    readonly property var c: jobs.conflict
    readonly property bool asking: c.name !== undefined
    readonly property var words: asking ? Logic.conflictText(c, Date.now()) : ({})

    onAskingChanged: {
        if (asking) {
            all.checked = false;
            open();
            // Once the buttons are laid out: Merge only shows for two folders.
            Qt.callLater(() => (pop.c.merge ? merge : keep).forceActiveFocus());
        } else {
            close();
        }
    }
    function pick(action) { jobs.answer(action, all.checked); }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(460, parent.width - 40)
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    // Esc (or anything else that closes it unanswered) stops the job.
    onClosed: if (asking) jobs.answer("cancel", false)
    padding: Theme.gapOut
    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.color: Qt.alpha(Theme.border, 0.7)
    }
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.bg, 0.5) }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Theme.motionBase; easing.type: Theme.easing } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: Theme.motionFast; easing.type: Theme.easingExit } }

    contentItem: ColumnLayout {
        spacing: Theme.gap
        Txt {
            Layout.fillWidth: true
            text: pop.words.heading || ""
            font.weight: Font.DemiBold
            elide: Text.ElideMiddle
        }
        GridLayout {
            columns: 2
            columnSpacing: Theme.gapOut
            rowSpacing: 2
            Txt { text: "Here now"; muted: true; small: true }
            Txt { text: pop.words.here || ""; small: true }
            Txt { text: "Coming in"; muted: true; small: true }
            Txt { text: pop.words.coming || ""; small: true }
        }
        Txt {
            Layout.fillWidth: true
            visible: text !== ""
            text: pop.words.hint || ""
            small: true
        }
        Txt {
            Layout.fillWidth: true
            text: pop.words.replaceNote || ""
            muted: true
            small: true
            wrapMode: Text.WordWrap
        }
        CheckBox {
            id: all
            visible: pop.asking && pop.c.left > 0
            text: "Do the same for the " + (pop.c.left === 1 ? "other one" : "other " + pop.c.left)
            font.family: Theme.fontUi
            palette.windowText: Theme.text
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap
            Btn { text: "Stop"; ToolTip.text: "Esc"; onClicked: pop.pick("cancel") }
            Item { Layout.fillWidth: true }
            Btn { text: "Skip"; onClicked: pop.pick("skip") }
            Btn { text: "Replace"; onClicked: pop.pick("replace") }
            Btn { id: keep; text: "Keep both"; primary: !pop.c.merge; onClicked: pop.pick("keep") }
            // Folder meets folder: what is coming goes into the one here; a file in it that
            // is already there asks again.
            Btn { id: merge; visible: !!pop.c.merge; text: "Merge"; primary: true; onClicked: pop.pick("merge") }
        }
    }
}
