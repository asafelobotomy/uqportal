import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "logic.js" as Logic

// Renames several things at once: swap a piece of text in every name, or number them after one
// name. The list shows each old name and what it becomes as you type; nothing is renamed while
// two would get one name or a name is taken. `ask` takes the things ([{name, path}]), the names
// already in the folder, and a function that does it and returns "" or why not.
Popup {
    id: pop
    property var items: []
    property var taken: []
    property var run: null
    property string mode: "replace"
    property string problem
    readonly property var plan: Logic.renamePlan(items.map(i => i.name), {
        mode: mode, find: find.text, replace: put.text, pattern: pattern.text, start: start.text
    }, taken)
    readonly property string blocked: Logic.renameProblem(plan)

    function ask(things, names, fn) {
        items = things;
        taken = names;
        run = fn;
        problem = "";
        find.text = put.text = "";
        pattern.text = "";
        start.text = "1";
        open();
        (mode === "replace" ? find : pattern).forceActiveFocus();
    }
    function confirm() {
        if (blocked !== "")
            return;
        problem = run(items.map(i => i.path), plan.map(p => p.to));
        if (problem === "")
            close();
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(520, parent.width - 40)
    modal: true
    focus: true
    padding: Theme.gapOut
    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.color: Qt.alpha(Theme.border, 0.7)
    }
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.bg, 0.5) }

    component Way: Btn {
        required property string way
        checkable: true
        checked: pop.mode === way
        primary: checked
        onClicked: {
            pop.mode = way;
            pop.problem = "";
            (way === "replace" ? find : pattern).forceActiveFocus();
        }
    }

    contentItem: ColumnLayout {
        spacing: Theme.gap
        Txt { text: "Rename " + pop.items.length + " items"; font.weight: Font.DemiBold }
        RowLayout {
            spacing: Theme.gap
            Way { way: "replace"; text: "Replace text" }
            Way { way: "number"; text: "Number them" }
        }
        RowLayout {
            visible: pop.mode === "replace"
            Layout.fillWidth: true
            spacing: Theme.gap
            Field {
                id: find
                Layout.fillWidth: true
                placeholderText: "Find"
                Accessible.name: "Text to find"
                Keys.onReturnPressed: pop.confirm()
                Keys.onEnterPressed: pop.confirm()
            }
            Field {
                id: put
                Layout.fillWidth: true
                placeholderText: "Replace with"
                Accessible.name: "Text to put in its place"
                Keys.onReturnPressed: pop.confirm()
                Keys.onEnterPressed: pop.confirm()
            }
        }
        RowLayout {
            visible: pop.mode === "number"
            Layout.fillWidth: true
            spacing: Theme.gap
            Field {
                id: pattern
                Layout.fillWidth: true
                placeholderText: "New name, with # where the number goes"
                Accessible.name: "New name; a run of # is the number"
                Keys.onReturnPressed: pop.confirm()
                Keys.onEnterPressed: pop.confirm()
            }
            Txt { text: "from"; muted: true }
            Field {
                id: start
                Layout.preferredWidth: 64
                validator: IntValidator { bottom: 0; top: 999999 }
                Accessible.name: "First number"
                Keys.onReturnPressed: pop.confirm()
                Keys.onEnterPressed: pop.confirm()
            }
        }
        ListView {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight, 208)
            clip: true
            model: pop.plan
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: UqScrollBar {}
            delegate: RowLayout {
                id: line
                required property var modelData
                width: ListView.view.width - ListView.view.ScrollBar.vertical.room
                height: 26
                spacing: 8
                Txt { Layout.preferredWidth: (line.width - 28) / 2; text: line.modelData.from; muted: true; elide: Text.ElideMiddle }
                Txt { text: "→"; muted: true }
                Txt {
                    Layout.fillWidth: true
                    text: line.modelData.to
                    elide: Text.ElideMiddle
                    color: line.modelData.problem !== "" ? Theme.error : Theme.text
                    font.weight: line.modelData.to !== line.modelData.from ? Font.DemiBold : Font.Normal
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: problemText.text !== ""
            Txt {
                id: problemText
                Layout.fillWidth: true
                text: pop.problem !== "" ? pop.problem : pop.blocked
                color: pop.problem !== "" || pop.plan.some(p => p.problem !== "") ? Theme.error : Theme.textMuted
                wrapMode: Text.WordWrap
                small: true
            }
            UqCopy {
                objectName: "problemCopy"
                copyText: pop.problem
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; onClicked: pop.close() }
            Btn { text: "Rename"; primary: true; enabled: pop.blocked === ""; onClicked: pop.confirm() }
        }
    }
}
