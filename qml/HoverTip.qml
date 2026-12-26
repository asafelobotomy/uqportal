import QtQuick
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// The preview on hover, as Dolphin's tooltips do it, but small: rest the pointer on a file or
// folder for a moment and a card beside the pointer shows its picture (a thumbnail, or the start
// of a text file) with its name, type, size, a picture's size in pixels or how much a folder
// holds, and when it changed. It goes as soon as the pointer moves to another row, leaves the
// list, presses a button, the list scrolls or a key moves the current row; after a click it waits
// for the next row. Settings › "Preview on hover" (`preview`) turns it off.
//
// It fills the list and takes no clicks; its HoverHandler sits on the list, so rows still see
// the pointer, and its PointHandler only watches presses.
Item {
    id: tip
    /// FileList.qml (its dialog, folderModel and fileAt) and its ListView.
    required property var pane
    required property var view
    readonly property bool on: App.config.preview !== "false"
    /// The row under the pointer (-1: none), and the one a press silenced until the pointer leaves it.
    property int row: -1
    property int quiet: -1
    /// What the card shows (null: no card).
    property var item: null
    property var facts: ({})
    property string text: ""
    property point at
    readonly property bool hasPic: !!item && !item.isDir && !!item.thumb && text === ""
    readonly property bool big: hasPic || text !== ""

    anchors.fill: parent
    z: 20

    function hide() {
        wait.stop();
        item = null;
    }
    function track() {
        const p = hover.point.position;
        const r = pane.fileAt(p.x, p.y);
        if (r !== row) {
            row = r;
            quiet = -1;
            hide();
        }
        if (item === null) {
            at = p;
            if (row >= 0 && row !== quiet && tip.on && tip.Window.active)
                wait.restart();
        }
    }
    function show() {
        const it = row >= 0 ? pane.folderModel.get(row) : null;
        if (!it || !it.name || !hover.hovered)
            return;
        facts = App.fs.hoverFacts(it.path, it.isDir);
        // Only text that has no thumbnail of its own; a picture comes from the thumbnail cache.
        text = !it.isDir && !it.thumb ? App.fs.textPreview(it.path, 2048, 9) : "";
        item = it;
    }

    Timer { id: wait; interval: 600; onTriggered: tip.show() }
    // On the list itself, not on this covering item: on Qt 6.12 a HoverHandler on an item over
    // the rows takes the hover from them, blocking or not (uQ's PanelWalker hit the same).
    HoverHandler {
        id: hover
        parent: tip.pane
        enabled: tip.on
        onPointChanged: tip.track()
        onHoveredChanged: if (!hovered) { tip.row = -1; tip.hide(); }
    }
    // Over the rows (this item is on top), so it sees a press before a row takes it.
    PointHandler {
        acceptedButtons: Qt.AllButtons
        onActiveChanged: if (active) { tip.quiet = tip.row; tip.hide(); }
    }
    Connections {
        target: tip.view
        function onContentYChanged() { tip.hide(); }
    }
    Connections {
        target: tip.pane
        function onCurrentChanged() { if (tip.view.activeFocus) tip.hide(); }
    }
    Connections {
        target: tip.pane.folderModel
        function onModelReset() { tip.hide(); }
    }

    Rectangle {
        id: card
        objectName: "hoverTip"
        visible: tip.item !== null
        readonly property var spot: Logic.tipPlace(tip.at.x, tip.at.y, width, height, tip.width, tip.height)
        x: spot.x
        y: spot.y
        width: tip.big ? 224 : Math.min(260, Math.max(180, lines.implicitWidth + 64 + Theme.gap * 2))
        height: body.implicitHeight + Theme.gap * 2
        radius: Theme.radius
        color: Theme.surface
        border.color: Qt.alpha(Theme.border, 0.7)
        opacity: visible ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Theme.motionFast } }

        GridLayout {
            id: body
            anchors.fill: parent
            anchors.margins: Theme.gap
            columns: tip.big ? 1 : 2
            columnSpacing: Theme.gap
            rowSpacing: Theme.gap
            // The picture: the thumbnail (or text) when there is one, else the type's icon, small.
            Rectangle {
                Layout.preferredWidth: tip.big ? card.width - Theme.gap * 2 : 48
                Layout.preferredHeight: tip.big ? 140 : 48
                Layout.alignment: Qt.AlignTop
                radius: Theme.radiusInner
                color: tip.big ? Theme.surfaceAlt : "transparent"
                clip: true
                Thumb {
                    anchors.fill: parent
                    anchors.margins: tip.big ? 4 : 0
                    visible: tip.text === ""
                    iconName: tip.item ? tip.item.icon : ""
                    path: tip.hasPic ? tip.item.path : ""
                    mime: tip.item ? tip.item.mime : ""
                    modified: tip.item ? tip.item.modified : 0
                    game: !!tip.item && !!tip.item.game
                    art: tip.item && tip.item.art || ""
                }
                Text {
                    anchors.fill: parent
                    anchors.margins: 6
                    visible: tip.text !== ""
                    text: tip.text
                    textFormat: Text.PlainText
                    color: Theme.text
                    font.family: Theme.fontMono
                    font.pointSize: Theme.smallSize - 1
                    elide: Text.ElideRight
                    clip: true
                }
            }
            ColumnLayout {
                id: lines
                Layout.fillWidth: true
                Layout.maximumWidth: tip.big ? card.width - Theme.gap * 2 : 260 - 48 - Theme.gap * 3
                spacing: 2
                Txt {
                    Layout.fillWidth: true
                    text: tip.item ? tip.item.name : ""
                    font.weight: Font.DemiBold
                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    maximumLineCount: 2
                    elide: Text.ElideMiddle
                }
                Repeater {
                    model: !tip.item ? [] : [
                        tip.item.broken ? "Broken link to " + tip.item.target : tip.item.isLink ? "Link to " + Logic.tilde(tip.item.target, App.fs.home) : "",
                        tip.item.isDir ? [Logic.countText(tip.facts.items, tip.facts.more), tip.pane.holds(tip.item)].filter(s => s).join(" · ")
                            : [App.fs.typeName(tip.item.mime), Logic.formatSize(tip.item.size, false)].filter(s => s).join(" · "),
                        tip.facts.width ? tip.facts.width + " × " + tip.facts.height + " pixels" : "",
                        tip.item.modified ? "Modified " + Logic.formatDate(tip.item.modified, Date.now()) : ""
                    ].filter(s => s !== "")
                    Txt {
                        required property string modelData
                        Layout.fillWidth: true
                        text: modelData
                        muted: true
                        small: true
                    }
                }
            }
        }
    }
}
