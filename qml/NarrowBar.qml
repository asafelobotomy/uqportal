import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "naming.js" as Naming

// The row under the top bar that narrows a search (or just this folder and the ones below it)
// by kind, by when things last changed and by size, and keeps searches to run again. Opened by
// the funnel beside the search box or Ctrl+Shift+F; closing it takes the narrowing off.
Rectangle {
    id: bar
    /// Pane.qml: it holds the choices (kind, changed, sized) and the folder.
    required property var pane
    readonly property bool some: pane.search !== "" || pane.kind !== "" || pane.changed !== "" || pane.sized !== ""
    height: visible ? 46 : 0
    color: Theme.surface
    onVisibleChanged: if (visible) kindBox.forceActiveFocus()

    component Choice: UqCombo {
        required property var choices
        required property string value
        signal chosen(string v)
        Layout.preferredWidth: 150
        implicitHeight: 30
        model: choices.map(c => c[1])
        currentIndex: Naming.indexOf(choices, value)
        onActivated: i => chosen(choices[i][0])
        Keys.onEscapePressed: bar.pane.toggleNarrow()
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Theme.gapOut
        anchors.rightMargin: Theme.gapOut
        spacing: Theme.gap
        Choice { id: kindBox; objectName: "narrowKind"; choices: Naming.KINDS; value: bar.pane.kind; Accessible.name: "Kind"; onChosen: v => bar.pane.kind = v }
        Choice { objectName: "narrowWhen"; choices: Naming.WHENS; value: bar.pane.changed; Accessible.name: "Last changed"; onChosen: v => bar.pane.changed = v }
        Choice { objectName: "narrowSize"; choices: Naming.SIZES; value: bar.pane.sized; Accessible.name: "Size"; onChosen: v => bar.pane.sized = v }
        Item { Layout.fillWidth: true }
        Btn {
            id: savedBtn
            implicitHeight: 30
            text: "Saved searches"
            onClicked: saved.open()
            UqMenu {
                id: saved
                y: savedBtn.height + 4
                width: 340
                readonly property var list: App.keeps.revision >= 0 ? App.keeps.searches() : []
                UqMenuItem {
                    text: "Save this search"
                    enabled: bar.some && bar.pane.folder.charAt(0) === "/"
                    onTriggered: {
                        const name = App.keeps.saveSearch({ folder: bar.pane.folder, text: bar.pane.search, kind: bar.pane.kind,
                                                            when: bar.pane.changed, size: bar.pane.sized });
                        if (name !== "")
                            bar.pane.noted("Saved as “" + name + "”.");
                        else
                            bar.pane.said("That search couldn't be saved.");
                    }
                }
                AppsMenu {
                    title: "Forget"
                    enabled: saved.list.length > 0
                    entries: saved.list
                    onPicked: e => App.keeps.forgetSearch(e.name)
                }
                MenuSeparator { visible: saved.list.length > 0 }
                Instantiator {
                    model: saved.list
                    delegate: UqMenuItem {
                        required property var modelData
                        text: modelData.name
                        onTriggered: bar.pane.runSearch(modelData)
                    }
                    onObjectAdded: (index, item) => saved.addItem(item)
                    onObjectRemoved: (index, item) => saved.removeItem(item)
                }
            }
        }
        Btn {
            implicitHeight: 30
            iconName: "window-close"
            ToolTip.text: "Close, and search without narrowing (Esc)"
            Accessible.name: "Close the narrowing row"
            onClicked: bar.pane.toggleNarrow()
        }
    }
}
