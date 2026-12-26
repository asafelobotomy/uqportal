import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import UqPortal
import "columns.js" as Columns
import "work.js" as Work

// Settings (the gear, Ctrl+,): what is chosen once and kept. The same settings are on uQ
// Settings' Files page; both write ~/.config/uqportal/config, and a change in one shows in the
// other at once. A picker leaves out what only the file manager has.
Popup {
    id: pop
    /// The file manager window; null in a picker.
    property var manager: null
    signal showKeys()
    readonly property var cfg: App.config
    readonly property var usual: App.defaults()

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(560, parent ? parent.width - 40 : 560)
    height: Math.min(implicitHeight, parent ? parent.height - 40 : 600)
    modal: true
    focus: true
    padding: 0
    background: Rectangle {
        radius: Theme.radius
        color: Theme.surface
        border.color: Qt.alpha(Theme.border, 0.7)
    }
    Overlay.modal: Rectangle { color: Qt.alpha(Theme.bg, 0.5) }
    onOpened: Qt.callLater(() => closeBtn.forceActiveFocus())

    component Heading: Txt {
        Layout.topMargin: 14
        color: Theme.accent
        font.weight: Font.DemiBold
    }
    // One setting: its words, the mark when it isn't at its default, and its control.
    component Line: RowLayout {
        id: line
        property string label
        property string hint
        property string key
        /// A value of it in words, for the mark.
        function words(value) { return value === "true" ? "On" : "Off"; }
        Layout.fillWidth: true
        Layout.minimumHeight: 38
        spacing: 12
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Txt { Layout.fillWidth: true; text: line.label; wrapMode: Text.WordWrap }
            Txt { Layout.fillWidth: true; visible: text !== ""; text: line.hint; muted: true; small: true; wrapMode: Text.WordWrap }
        }
        UqChangedMark {
            on: Theme.tokens.highlightChanged !== false
            changed: pop.cfg[line.key] !== pop.usual[line.key]
            defaultText: line.words(pop.usual[line.key])
            settingName: line.label
            accent: Theme.accent
            radius: Theme.radiusControl
            onPutBack: App.setConfig(line.key, pop.usual[line.key])
        }
    }
    component OnOff: Line {
        id: sw
        ThemedSwitch {
            objectName: "set-" + sw.key
            checked: pop.cfg[sw.key] === "true"
            Accessible.name: sw.label
            onToggled: App.setConfig(sw.key, checked ? "true" : "false")
        }
    }
    component Choice: Line {
        id: ch
        property var choices: []
        function words(value) { return Work.wordsFor(choices, value); }
        UqCombo {
            objectName: "set-" + ch.key
            Layout.preferredWidth: 200
            model: ch.choices.map(c => c[1])
            currentIndex: ch.choices.findIndex(c => c[0] === pop.cfg[ch.key])
            Accessible.name: ch.label
            onActivated: i => App.setConfig(ch.key, ch.choices[i][0])
        }
    }

    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.gapOut
            Txt { Layout.fillWidth: true; text: "Settings"; font.weight: Font.DemiBold; font.pointSize: Theme.bodySize + 3 }
            Btn { id: closeBtn; objectName: "settingsClose"; iconName: "window-close"; ToolTip.text: "Close (Esc)"; onClicked: pop.close() }
        }
        Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Qt.alpha(Theme.border, 0.5) }
        UqScrollView {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            contentHeight: rows.implicitHeight + 2 * Theme.gapOut
            ColumnLayout {
                id: rows
                x: Theme.gapOut + 4
                width: scroll.availableWidth - 2 * x
                spacing: 2

                Heading { text: "View" }
                Line {
                    label: "Show files as"
                    key: "view"
                    function words(value) { return ({ list: "List", grid: "Grid", columns: "Folder columns" })[value] || ""; }
                    ViewIcons { tabs: true; choices: Work.viewIcons(pop.cfg.view, v => App.setConfig("view", v)) }
                }
                OnOff { label: "Remember the view of each folder"; hint: "Each keeps its own view, sort, groups and zoom"; key: "per_folder_view" }
                OnOff { label: "Show hidden files"; hint: "Ctrl+H"; key: "show_hidden" }
                OnOff { label: "Folders first"; key: "folders_first" }
                OnOff { label: "Thumbnails"; key: "thumbnails" }
                OnOff { label: "Preview on hover"; key: "preview" }
                Choice { visible: !!pop.manager; label: "Folder sizes"; hint: "Space used, counted this far down"; key: "folder_sizes"; choices: Work.FOLDER_SIZES }

                Heading { text: "List" }
                OnOff { label: "Folders open in place"; hint: "The arrow beside a folder shows what it holds under it"; key: "expand" }
                Line {
                    label: "Columns"
                    key: "columns"
                    function words(value) {
                        return Columns.ALL.filter(c => value.split(",").indexOf(c.key) >= 0).map(c => c.label).join(", ") || "Name only";
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 6
                    spacing: 6
                    Repeater {
                        model: Columns.ALL
                        Btn {
                            required property var modelData
                            readonly property string chosen: pop.cfg.columns || Columns.USUAL
                            readonly property bool shown: chosen.split(",").indexOf(modelData.key) >= 0
                            objectName: "column-" + modelData.key
                            implicitHeight: 30
                            text: (shown ? "✓ " : "") + modelData.label
                            Accessible.name: modelData.label + (shown ? ", shown" : ", not shown")
                            onClicked: App.setConfig("columns", Columns.toggled(chosen, modelData.key))
                        }
                    }
                }

                Heading { text: "Search" }
                OnOff { label: "Search subfolders too"; key: "search_below" }
                OnOff { label: "Search inside files too"; hint: "Text files, with three or more letters typed"; key: "search_inside" }

                Heading { text: "File manager"; visible: !!pop.manager }
                ColumnLayout {
                    visible: !!pop.manager
                    Layout.fillWidth: true
                    spacing: 2
                    OnOff { label: "Open with one click"; key: "single_click" }
                    OnOff { label: "Ask before moving to the trash"; key: "confirm_trash" }
                    OnOff { label: "Open last time's tabs"; key: "restore_tabs" }
                    OnOff { label: "Git state dots on repo folders"; hint: "Needs GutCheck"; key: "git_dots" }
                    RowLayout {
                        Layout.minimumHeight: 38
                        Txt { Layout.fillWidth: true; text: "Right-click menu entries" }
                        Btn {
                            text: "Choose…"
                            implicitHeight: 32
                            Accessible.name: "Choose right-click menu entries"
                            onClicked: { pop.close(); pop.manager.actions.chooseEntries(); }
                        }
                    }
                    RowLayout {
                        Layout.minimumHeight: 38
                        Txt { Layout.fillWidth: true; text: "Keyboard shortcuts" }
                        Btn {
                            text: "Show… (F1)"
                            implicitHeight: 32
                            Accessible.name: "Show the keyboard shortcuts"
                            onClicked: { pop.close(); pop.showKeys(); }
                        }
                    }
                }

                Heading { text: "Side list and file picker" }
                OnOff { label: "Show Recent in the side list"; key: "show_recent" }
                Choice { label: "The picker starts in"; key: "start_in"; choices: Work.STARTS }
            }
        }
    }
}
