import QtQuick
import QtMultimedia
import UqPortal
import "extras.js" as Extras

// Quick look's player: a film or a song plays where its thumbnail was, with a line that shows
// how far it is. P pauses and goes on, Shift+Left and Shift+Right step ten seconds (QuickLook's
// keys). Loaded only for something to play, so a system without Qt Multimedia still gets the
// rest of Quick look.
Item {
    id: player
    /// The file to play.
    property string path
    /// Its icon, shown for a song (which has no picture of its own).
    property string iconName
    readonly property bool playing: media.playbackState === MediaPlayer.PlayingState
    readonly property string problem: media.error !== MediaPlayer.NoError ? "This can't be played here: " + media.errorString : ""
    function toggle() {
        if (playing)
            media.pause();
        else
            media.play();
    }
    function step(ms) { media.position = Math.max(0, Math.min(media.duration, media.position + ms)); }
    onPathChanged: Qt.callLater(media.play)
    Component.onCompleted: Qt.callLater(media.play)

    MediaPlayer {
        id: media
        source: player.path === "" ? "" : "file://" + player.path.split("/").map(encodeURIComponent).join("/")
        videoOutput: screen
        audioOutput: AudioOutput {}
        onPlaybackStateChanged: if (playbackState === MediaPlayer.PlayingState) console.info("quick look: playing", player.path)
    }
    VideoOutput {
        id: screen
        anchors.fill: parent
        anchors.bottomMargin: 34
        visible: media.hasVideo
    }
    Image {
        anchors.centerIn: screen
        visible: !media.hasVideo
        source: player.iconName !== "" ? "image://icon/" + player.iconName : ""
        sourceSize: Qt.size(128, 128)
    }
    Txt {
        anchors.centerIn: screen
        width: screen.width - 40
        visible: player.problem !== ""
        text: player.problem
        color: Theme.error
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
    }
    // How far it is: the line fills as it plays, and a click on it goes there.
    Row {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 26
        spacing: Theme.gap
        Txt { id: state; anchors.verticalCenter: parent.verticalCenter; width: 22; text: player.playing ? "▶" : "⏸"; muted: true; Accessible.name: player.playing ? "Playing" : "Paused" }
        Rectangle {
            id: track
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - state.width - times.width - 2 * parent.spacing
            height: 6
            radius: 3
            color: Qt.alpha(Theme.border, 0.8)
            Rectangle {
                objectName: "lookProgress"
                width: media.duration > 0 ? parent.width * media.position / media.duration : 0
                height: parent.height
                radius: 3
                color: Theme.accent
            }
// uq-nav: Shift+Left and Shift+Right step through it, P pauses (QuickLook.qml's keys)
            MouseArea {
                anchors.fill: parent
                anchors.margins: -8
                onClicked: m => media.position = Math.max(0, Math.min(1, (m.x - 8) / track.width)) * media.duration
            }
        }
        Txt {
            id: times
            anchors.verticalCenter: parent.verticalCenter
            text: Extras.clock(media.position) + " / " + Extras.clock(media.duration)
            muted: true
            small: true
        }
    }
}
