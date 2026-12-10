import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal

// A provider's preview before anything changes (menuprovider.h): what it will run, its warnings,
// how to undo it, and the repo's name to type when the provider asks for it. Entries that need
// words first (a commit message, a branch, owner/name to clone) ask for them here too. A safe
// entry skips the preview: it runs at once and the job bar says how it went. Cancel has the
// keyboard, so Enter alone never runs a plan.
Popup {
    id: pop
    property var acts
    property var provider: null
    property string folder
    property var entry: null
    property var plan: null
    /// "ask" (words needed), "wait" (planning), "show" (the preview), "run" (applying).
    property string stage: "ask"
    property string problem

    function start(p, f, e) {
        provider = p;
        folder = f;
        entry = e;
        plan = null;
        problem = "";
        if (e.needs && e.needs.length > 0) {
            stage = "ask";
            fields.model = e.needs;
            open();
            return;
        }
        ask(e.action);
    }
    function ask(action) {
        stage = "wait";
        App.menus.plan(provider.id, folder, action);
    }
    function askWithWords() {
        const action = Object.assign({}, entry.action);
        for (let i = 0; i < fields.count; ++i) {
            const v = fields.itemAt(i).text.trim();
            if (v === "") {
                problem = "Fill in " + entry.needs[i].label.toLowerCase() + " first.";
                return;
            }
            action[entry.needs[i].name] = v;
        }
        close();
        ask(action);
    }
    function run() {
        stage = "run";
        close();
        acts.host.say && acts.host.say(plan.title + "…");
        App.menus.apply(provider.id, plan.token, plan.confirmName !== "" ? typed.text.trim() : "");
    }

    Connections {
        target: App.menus
        function onPlanned(id, folder, p) {
            if (pop.stage !== "wait" || !pop.provider || id !== pop.provider.id || folder !== pop.folder)
                return;
            if (!p.ok) {
                pop.stage = "ask";
                pop.acts.report(p.error);
                return;
            }
            pop.plan = p;
            if (p.safe && pop.entry.safe) {
                pop.run();
                return;
            }
            pop.stage = "show";
            typed.text = "";
            pop.open();
            // A typed name is the way ahead, so it gets the keyboard; else Cancel has it.
            (p.confirmName !== "" ? typed : cancel).forceActiveFocus();
        }
        function onApplied(id, r) {
            if (pop.stage !== "run" || !pop.provider || id !== pop.provider.id)
                return;
            pop.stage = "ask";
            if (r.ok && r.warnings && r.warnings.length)
                pop.acts.report(pop.plan.title + ": " + r.warnings.join(" "));
            else if (r.ok)
                pop.acts.host.say && pop.acts.host.say("Done: " + pop.plan.title + "." + (r.note ? " " + r.note : ""));
            else
                pop.acts.report(pop.plan.title + ": " + r.error);
        }
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(560, parent.width - 40)
    modal: true
    focus: true
    padding: Theme.gapOut
    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.color: Qt.alpha(Theme.border, 0.7)
    }
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.bg, 0.5) }

    contentItem: ColumnLayout {
        spacing: Theme.gap
        Txt {
            Layout.fillWidth: true
            text: pop.stage === "show" && pop.plan ? pop.plan.title : (pop.entry ? pop.entry.name.replace(/…$/, "") : "")
            font.weight: Font.DemiBold
            wrapMode: Text.WordWrap
        }
        // Words the entry needs before it can be planned.
        Repeater {
            id: fields
            model: []
            Field {
                required property var modelData
                required property int index
                visible: pop.stage === "ask"
                Layout.fillWidth: true
                placeholderText: modelData.label
                Accessible.name: modelData.label
                Keys.onReturnPressed: pop.askWithWords()
                Keys.onEnterPressed: pop.askWithWords()
                onTextEdited: pop.problem = ""
                Component.onCompleted: if (index === 0) forceActiveFocus()
            }
        }
        // The preview: each command on its own line, then the warnings, the note and the undo.
        Repeater {
            model: pop.stage === "show" && pop.plan ? pop.plan.commands : []
            Txt {
                required property string modelData
                Layout.fillWidth: true
                text: "• " + modelData
                wrapMode: Text.WrapAnywhere
            }
        }
        Repeater {
            model: pop.stage === "show" && pop.plan ? pop.plan.warnings : []
            Txt {
                required property string modelData
                Layout.fillWidth: true
                text: modelData
                color: Theme.warning
                wrapMode: Text.WordWrap
            }
        }
        Txt {
            Layout.fillWidth: true
            visible: pop.stage === "show" && !!pop.plan && (pop.plan.note !== "" || pop.plan.undo !== "")
            text: !pop.plan ? "" : [pop.plan.note, pop.plan.undo !== "" ? "To undo: " + pop.plan.undo : ""].filter(s => s !== "").join("\n")
            muted: true
            wrapMode: Text.WordWrap
        }
        Field {
            id: typed
            visible: pop.stage === "show" && !!pop.plan && pop.plan.confirmName !== ""
            Layout.fillWidth: true
            placeholderText: pop.plan ? "Type " + pop.plan.confirmName + " to go ahead" : ""
            Accessible.name: placeholderText
            Keys.onReturnPressed: if (pop.plan && text.trim() === pop.plan.confirmName) pop.run()
            Keys.onEnterPressed: if (pop.plan && text.trim() === pop.plan.confirmName) pop.run()
        }
        Txt {
            Layout.fillWidth: true
            visible: pop.problem !== ""
            text: pop.problem
            color: Theme.error
            wrapMode: Text.WordWrap
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.gap
            spacing: Theme.gap
            Item { Layout.fillWidth: true }
            Btn {
                id: cancel
                text: "Cancel"
                onClicked: { pop.stage = "ask"; pop.close(); }
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
            }
            Btn {
                primary: true
                text: pop.stage === "show" ? "Run" : "Preview"
                enabled: pop.stage !== "show" || !pop.plan || pop.plan.confirmName === "" || typed.text.trim() === pop.plan.confirmName
                onClicked: pop.stage === "show" ? pop.run() : pop.askWithWords()
            }
        }
    }
}
