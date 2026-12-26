import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "columns.js" as Columns

// The list's headings: Name, then the chosen columns (Settings › Columns, or a right-click here).
// A click sorts by a column and a second click turns that sort round; the sorted one carries an
// arrow, ↓ for its own direction (A to Z, newest, largest), ↑ reversed. Drag the left edge of a
// column to widen it; a double click there puts its usual width back.
RowLayout {
    id: head
    /// FileList.qml.
    required property var list
    spacing: Theme.gap

    component Heading: Txt {
        id: one
        property string key
        property string label
        readonly property bool sorted: key !== "" && head.list.dialog.viewOf("sort") === key
        readonly property bool reversed: head.list.dialog.viewOf("sort_reverse") === "true"
        text: label + (sorted ? (reversed ? " ↑" : " ↓") : "")
        muted: !sorted
        small: true
        elide: Text.ElideRight
        font.weight: sorted ? Font.DemiBold : Font.Normal
        Accessible.role: Accessible.ColumnHeader
        Accessible.name: label + (sorted ? (reversed ? ", sorted the other way" : ", sorted") : "")
        UqTapArea {
            anchors.fill: parent
            anchors.margins: -3
            keys: one.key !== ""
            menu: true
            name: one.key !== "" ? "Sort by " + one.label + (one.sorted ? ", the other way" : "") : one.label
            onActivated: {
                if (one.key === "")
                    return;
                if (one.sorted) {
                    head.list.dialog.setView("sort_reverse", one.reversed ? "false" : "true");
                } else {
                    head.list.dialog.setView("sort", one.key);
                    head.list.dialog.setView("sort_reverse", "false");
                }
            }
            onMenuRequested: chooser.popup()
        }
    }

    Heading { Layout.fillWidth: true; label: "Name"; key: head.list.listed ? "" : "name" }
    Repeater {
        model: head.list.cols
        delegate: Heading {
            id: col
            required property var modelData
            Layout.preferredWidth: modelData.width
            label: Columns.heading(modelData, head.list.dialog.folder)
            key: head.list.listed ? "" : modelData.sort
            horizontalAlignment: modelData.right ? Text.AlignRight : Text.AlignLeft
            // The edge between this column and the one before it: drag it to make this one wider.
// uq-nav: the pointer only sizes columns; they fit the window by themselves (Columns.fitting)
            MouseArea {
                x: -head.spacing / 2 - 4
                width: 8
                height: parent.height + 6
                y: -3
                cursorShape: Qt.SplitHCursor
                property real startX: 0
                property real startW: 0
                onPressed: m => { startX = mapToItem(head, m.x, 0).x; startW = col.width; }
                onPositionChanged: m => {
                    if (pressed)
                        head.list.setWidth(col.modelData.key, Math.round(startW + startX - mapToItem(head, m.x, 0).x));
                }
                onDoubleClicked: head.list.setWidth(col.modelData.key, 0)
            }
        }
    }

    UqMenu {
        id: chooser
        Repeater {
            model: Columns.ALL
            delegate: UqMenuItem {
                required property var modelData
                readonly property string chosen: App.config.columns || Columns.USUAL
                text: modelData.label
                checkable: true
                checked: chosen.split(",").indexOf(modelData.key) >= 0
                onTriggered: App.setConfig("columns", Columns.toggled(chosen, modelData.key))
            }
        }
    }
}
