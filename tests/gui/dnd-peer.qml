import QtQuick
import QtQuick.Window

// Another app for smoke.sh's drag and drop check: the top half drags the file named by the
// last argument (as a file:// URI), the bottom half takes drops and shows what came in its
// title ("DnD got file://…"), which xdotool reads.
Window {
    id: win
    title: "DnD peer"
    width: 280
    height: 400
    visible: true
    readonly property string file: Qt.application.arguments[Qt.application.arguments.length - 1]

    Rectangle {
        id: source
        width: parent.width
        height: parent.height / 2
        color: "#3a6"
        Text { anchors.centerIn: parent; text: "drag me"; color: "white" }
        DragHandler { id: dh; target: null }
        Drag.active: dh.active
        Drag.dragType: Drag.Automatic
        Drag.supportedActions: Qt.CopyAction
        Drag.mimeData: ({ "text/uri-list": "file://" + file.split("/").map(encodeURIComponent).join("/") })
    }
    Rectangle {
        y: parent.height / 2
        width: parent.width
        height: parent.height / 2
        color: drop.containsDrag ? "#c63" : "#36c"
        Text { anchors.centerIn: parent; text: "drop here"; color: "white" }
        DropArea {
            id: drop
            anchors.fill: parent
            onDropped: d => {
                win.title = "DnD got " + d.urls.join(" ");
                d.acceptProposedAction();
            }
        }
    }
}
