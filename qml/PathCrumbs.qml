import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// The folder as a row of buttons, Home first when it is inside home. A click on the empty space
// to the right (or the pencil) switches to typing a path.
Item {
    id: crumbs
    property string path
    property string home
    signal picked(string path)
    signal editRequested

    implicitHeight: 34

// uq-nav: Ctrl+L types a location (FileDialog and Manager Shortcuts)
    MouseArea {
        anchors.fill: parent
        onClicked: crumbs.editRequested()
    }
    Flickable {
        id: flick
        anchors.left: parent.left
        anchors.right: edit.left
        anchors.rightMargin: 4
        height: parent.height
        contentWidth: row.width
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        onContentWidthChanged: contentX = Math.max(0, contentWidth - width)

        Row {
            id: row
            height: parent.height
            spacing: 2
            Repeater {
                model: Logic.crumbs(crumbs.path, crumbs.home, App.network.placeFor(crumbs.path))
                delegate: Row {
                    required property var modelData
                    required property int index
                    height: row.height
                    spacing: 2
                    // The arrow before a step lists the folders beside it, as Dolphin's and
                    // Explorer's path bars do: a click on one goes there.
                    Txt {
                        id: arrow
                        objectName: "crumbArrow"
                        visible: index > 0
                        height: parent.height
                        width: visible ? implicitWidth + 8 : 0
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        text: "›"
                        muted: !arrowHover.hovered
                        HoverHandler { id: arrowHover; cursorShape: Qt.PointingHandCursor }
// uq-nav: Ctrl+L types a location, and Tab there lists the same folders
                        TapHandler {
                            onTapped: {
                                const above = App.fs.parentOf(modelData.path);
                                beside.showEntries(App.fs.complete(above === "/" ? "/" : above + "/", "/", true).map(p => {
                                    const clean = p.replace(/\/+$/, "");
                                    return { label: clean.split("/").pop(), path: clean, name: clean };
                                }));
                            }
                        }
                        HistoryMenu { id: beside; y: arrow.height; onPicked: e => crumbs.picked(e.path) }
                    }
                    Btn {
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.label
                        iconName: index === 0 && modelData.label === "Home" ? "user-home" : ""
                        checked: modelData.path === crumbs.path
                        onClicked: crumbs.picked(modelData.path)
                    }
                }
            }
        }
    }
    Btn {
        id: edit
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        iconName: "document-edit"
        ToolTip.text: "Type a location (Ctrl+L)"
        onClicked: crumbs.editRequested()
    }
}
