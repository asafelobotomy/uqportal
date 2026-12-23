import QtQuick
import UqPortal

// A file's thumbnail, with its type's icon until (and unless) one comes. Thumbnails load off
// the window's thread (image://thumb, thumbprovider.h); theme icons never do.
Item {
    id: thumb
    property string iconName
    property string path // "" for icon only
    property string mime
    property double modified
    property bool game: false // a game: its cartridge, card or disc (core/romart.h)…
    property string art // …with this cover on it
    property bool dim: false
    property bool link: false   // a symbolic link: the arrow in its corner…
    property bool broken: false // …or the mark of one that leads nowhere

    opacity: dim ? 0.6 : 1
    Image {
        anchors.centerIn: parent
        readonly property int edge: Math.round(Math.min(thumb.width, thumb.height) * (thumb.width > 40 ? 0.72 : 1))
        width: edge
        height: edge
        visible: !pic.visible
        source: thumb.iconName ? "image://icon/" + thumb.iconName : ""
        sourceSize: Qt.size(edge, edge)
    }
    Image {
        id: pic
        anchors.fill: parent
        asynchronous: true
        cache: true
        fillMode: Image.PreserveAspectFit
        visible: status === Image.Ready && implicitWidth > 0 // no picture: ready, but empty
        sourceSize: Qt.size(thumb.width > 40 ? 256 : 128, thumb.width > 40 ? 256 : 128)
        source: thumb.path === "" ? ""
            : "image://thumb/" + encodeURIComponent(thumb.path) + "?" + thumb.mime + "&" + thumb.modified
                + (thumb.game ? "&" + thumb.iconName + "&" + encodeURIComponent(thumb.art) : "")
    }
    // The corner mark every file manager gives a link.
    Rectangle {
        objectName: "linkMark"
        visible: thumb.link
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        readonly property int edge: Math.max(10, Math.round(Math.min(thumb.width, thumb.height) * (thumb.width > 40 ? 0.26 : 0.5)))
        width: edge
        height: edge
        radius: 3
        color: thumb.broken ? Theme.error : Theme.surface
        border.width: 1
        border.color: thumb.broken ? Theme.error : Theme.border
        Image {
            anchors.fill: parent
            anchors.margins: 1
            source: "image://icon/" + (thumb.broken ? "emblem-unreadable" : "emblem-symbolic-link")
            sourceSize: Qt.size(width, height)
        }
    }
}
