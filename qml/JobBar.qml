import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic
import "work.js" as Work

// The strip above the dialog's bottom while a copy or move runs (App.jobs): what it is doing, how
// far it is, how fast and how long still, how many more wait, Pause and Stop. After a job it says what was skipped, for a moment.
Rectangle {
    id: bar
    readonly property var jobs: App.jobs
    property string note

    visible: jobs.busy || note !== ""
    implicitHeight: visible ? row.implicitHeight + 2 * Theme.gap : 0
    color: Theme.surfaceAlt
    Accessible.role: Accessible.StatusBar
    Accessible.name: jobs.busy ? jobs.label : note

    Connections {
        target: bar.jobs
        function onFinished(error, folder, note) {
            bar.note = note;
            if (note !== "")
                forget.restart();
        }
    }
    /// Shows `text` for a moment (a drive that can be pulled out now).
    function say(text) {
        note = text;
        if (text !== "")
            forget.restart();
    }
    Timer { id: forget; interval: 8000; onTriggered: bar.note = "" }

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.margins: Theme.gap
        anchors.leftMargin: Theme.gapOut
        anchors.rightMargin: Theme.gapOut
        spacing: Theme.gapOut

        Txt {
            Layout.preferredWidth: Math.min(implicitWidth, bar.width * 0.5)
            text: bar.jobs.busy ? bar.jobs.label : bar.note
            elide: Text.ElideMiddle
            small: true
        }
        Rectangle {
            id: track
            visible: bar.jobs.busy
            Layout.fillWidth: true
            Layout.minimumWidth: 80
            implicitHeight: 6
            radius: 3
            color: Qt.alpha(Theme.border, 0.5)
            clip: true
            Rectangle {
                // Known size: the part done. Unknown: a third of the track, sliding.
                readonly property bool known: bar.jobs.progress >= 0
                property real slide: 0
                x: known ? 0 : slide
                width: known ? track.width * Math.min(1, bar.jobs.progress) : track.width / 3
                height: parent.height
                radius: parent.radius
                color: Theme.accent
                SequentialAnimation on slide {
                    running: bar.jobs.busy && bar.jobs.progress < 0 && !Theme.reduceMotion
                    loops: Animation.Infinite
                    NumberAnimation { from: 0; to: track.width * 2 / 3; duration: 900; easing.type: Easing.InOutSine }
                    NumberAnimation { from: track.width * 2 / 3; to: 0; duration: 900; easing.type: Easing.InOutSine }
                }
            }
        }
        Txt {
            visible: bar.jobs.busy && bar.jobs.progress >= 0
            text: Math.round(Math.min(1, bar.jobs.progress) * 100) + "%"
            small: true
            muted: true
        }
        Txt {
            objectName: "pace"
            visible: text !== ""
            text: bar.jobs.busy ? Work.paceText(bar.jobs.rate, bar.jobs.secondsLeft, bar.jobs.paused) : ""
            small: true
            muted: true
        }
        Txt {
            visible: text !== ""
            text: bar.jobs.busy ? Logic.waitingText(bar.jobs.waiting) : ""
            small: true
            muted: true
        }
        Item { visible: !bar.jobs.busy; Layout.fillWidth: true }
        Btn {
            visible: bar.jobs.busy
            implicitHeight: 26
            text: bar.jobs.paused ? "Go on" : "Pause"
            Accessible.name: bar.jobs.paused ? "Go on with the copy" : "Pause the copy"
            onClicked: bar.jobs.paused = !bar.jobs.paused
        }
        Btn {
            visible: bar.jobs.busy
            implicitHeight: 26
            text: "Stop"
            onClicked: bar.jobs.cancel()
        }
    }
}
