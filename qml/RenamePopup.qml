import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "naming.js" as Naming

// Renames several things at once: swap a piece of text in every name, number them after one
// name, change the letters' case, or put some text or each one's date before or after the name. The list shows each old name and what it becomes as you type; nothing is renamed while
// two would get one name or a name is taken. `ask` takes the things ([{name, path, modified}]), the names
// already in the folder, and a function that does it and returns "" or why not.
Popup {
    id: pop
    property var items: []
    property var taken: []
    property var run: null
    property string mode: "replace"
    property string problem
    /// "case": lower, upper, title or first. "add" and "date": after the name, not before it.
    property string how: "lower"
    property bool after: false
    readonly property var plan: Naming.renamePlan(items.map(i => i.name), {
        mode: mode, find: find.text, replace: put.text, pattern: pattern.text, start: start.text,
        how: how, text: added.text, after: after, dates: items.map(i => i.modified || 0)
    }, taken)
    readonly property string blocked: Naming.renameProblem(plan)
    function focusFirst() {
        const f = mode === "replace" ? find : mode === "number" ? pattern : mode === "add" ? added : null;
        if (f)
            f.forceActiveFocus();
    }

    function ask(things, names, fn) {
        items = things;
        taken = names;
        run = fn;
        problem = "";
        find.text = put.text = added.text = "";
        pattern.text = "";
        start.text = "1";
        open();
        focusFirst();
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
    width: Math.min(620, parent.width - 40)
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
            pop.focusFirst();
        }
    }
    component Side: Btn {
        required property bool last
        text: last ? "After the name" : "Before the name"
        checkable: true
        checked: pop.after === last
        primary: checked
        onClicked: pop.after = last
    }

    contentItem: ColumnLayout {
        spacing: Theme.gap
        Txt { text: "Rename " + pop.items.length + " items"; font.weight: Font.DemiBold }
        Flow {
            Layout.fillWidth: true
            spacing: Theme.gap
            Repeater {
                model: Naming.WAYS
                Way { required property var modelData; way: modelData[0]; text: modelData[1] }
            }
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
        RowLayout {
            visible: pop.mode === "case"
            Layout.fillWidth: true
            spacing: Theme.gap
            Repeater {
                model: Naming.CASES
                Btn {
                    required property var modelData
                    text: modelData[1]
                    checkable: true
                    checked: pop.how === modelData[0]
                    primary: checked
                    onClicked: pop.how = modelData[0]
                }
            }
        }
        RowLayout {
            visible: pop.mode === "add" || pop.mode === "date"
            Layout.fillWidth: true
            spacing: Theme.gap
            Field {
                id: added
                visible: pop.mode === "add"
                Layout.fillWidth: true
                placeholderText: "Text to add"
                Accessible.name: "Text to add to each name"
                Keys.onReturnPressed: pop.confirm()
                Keys.onEnterPressed: pop.confirm()
            }
            Txt { visible: pop.mode === "date"; Layout.fillWidth: true; text: "The day each was last changed, as 2026-03-09"; muted: true; small: true; elide: Text.ElideRight }
            Side { last: false }
            Side { last: true }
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
