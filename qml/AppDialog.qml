import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import UqPortal
import "logic.js" as Logic

// Open with: the apps the portal offers for a file or link, the last one used first and
// selected. Type to search, arrows to move, Enter or a double click opens. The answer is
// ctl.accept([appId]).
Window {
    id: win
    required property QtObject ctl
    readonly property var req: ctl.req
    readonly property var apps: Logic.filterApps(sorted(ctl.choices), search.text)
    property string chosen: ""

    title: Logic.openWithHeading(req)
    width: 460
    height: 540
    minimumWidth: 360
    minimumHeight: 360
    color: Theme.bg
    flags: Qt.Dialog
    modality: req.modal === false ? Qt.NonModal : Qt.ApplicationModal

    palette.window: Theme.bg
    palette.base: Theme.surface
    palette.text: Theme.text
    palette.windowText: Theme.text
    palette.highlight: Theme.accent
    palette.highlightedText: Theme.accentText

    /// The last choice first, the rest as the portal ordered them.
    function sorted(list) {
        const last = list.filter(a => a.id === req.lastChoice);
        return last.concat(list.filter(a => a.id !== req.lastChoice));
    }
    function open(id) {
        if (id)
            ctl.accept([id]);
    }

    onAppsChanged: {
        if (!apps.some(a => a.id === chosen))
            chosen = apps.length > 0 ? apps[0].id : "";
    }

    Shortcut { sequences: [StandardKey.Cancel]; onActivated: search.text !== "" ? search.text = "" : win.ctl.cancel() }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.gapOut
        spacing: Theme.gap

        RowLayout {
            spacing: Theme.gap
            Layout.fillWidth: true
            Image {
                source: "image://icon/" + (win.req.contentType ? win.req.contentType.replace("/", "-") : "system-run")
                sourceSize: Qt.size(32, 32)
                Layout.preferredWidth: 32
                Layout.preferredHeight: 32
            }
            ColumnLayout {
                spacing: 0
                Layout.fillWidth: true
                Txt {
                    Layout.fillWidth: true
                    text: win.title
                    font.pointSize: Theme.headingSize * 0.8
                    font.weight: Font.DemiBold
                }
                Txt {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: [win.req.contentLabel, Logic.subtitle(win.req)].filter(s => s).join(" · ")
                    muted: true
                    small: true
                }
            }
        }
        Field {
            id: search
            Layout.fillWidth: true
            placeholderText: "Search apps"
            Accessible.name: "Search apps"
            focus: true
            Keys.onDownPressed: list.incrementCurrentIndex()
            Keys.onUpPressed: list.decrementCurrentIndex()
            Keys.onReturnPressed: win.open(win.chosen)
            Keys.onEnterPressed: win.open(win.chosen)
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Theme.radius
            color: Theme.surface
            border.color: Qt.alpha(Theme.border, 0.5)

            ListView {
                id: list
                anchors.fill: parent
                anchors.margins: Theme.gapIn
                clip: true
                model: win.apps
                spacing: 2
                currentIndex: win.apps.findIndex(a => a.id === win.chosen)
                onCurrentIndexChanged: if (currentIndex >= 0) win.chosen = win.apps[currentIndex].id
                keyNavigationEnabled: true
                boundsBehavior: Flickable.StopAtBounds
                Accessible.role: Accessible.List
                Accessible.name: "Apps"
                ScrollBar.vertical: UqScrollBar {}
                Keys.onReturnPressed: win.open(win.chosen)

                delegate: ItemDelegate {
                    id: row
                    required property var modelData
                    readonly property bool picked: modelData.id === win.chosen
                    width: ListView.view.width - ListView.view.ScrollBar.vertical.room
                    height: 52
                    hoverEnabled: true
                    Accessible.name: modelData.name
                    background: UqPick {
                        id: pick
                        selected: row.picked
                        hovered: row.hovered
                    }
                    contentItem: RowLayout {
                        spacing: Theme.gap + 2
                        Image {
                            source: "image://icon/" + row.modelData.icon
                            sourceSize: Qt.size(32, 32)
                            Layout.preferredWidth: 32
                            Layout.preferredHeight: 32
                            Layout.leftMargin: 4
                        }
                        ColumnLayout {
                            spacing: 0
                            Layout.fillWidth: true
                            Txt {
                                Layout.fillWidth: true
                                text: row.modelData.name
                                color: pick.ink
                                font.weight: row.picked ? Font.DemiBold : Font.Normal
                            }
                            Txt {
                                Layout.fillWidth: true
                                visible: text !== ""
                                text: row.modelData.id === win.req.lastChoice ? "Last used" + (row.modelData.comment ? " · " + row.modelData.comment : "")
                                    : row.modelData.comment
                                color: pick.inkMuted
                                small: true
                            }
                        }
                    }
                    onClicked: win.chosen = modelData.id
                    onDoubleClicked: win.open(modelData.id)
                }
            }
            Txt {
                anchors.centerIn: parent
                visible: list.count === 0
                muted: true
                text: search.text !== "" ? "No app matches “" + search.text + "”." : "No installed app can open this."
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gap
            Item { Layout.fillWidth: true }
            Btn { text: "Cancel"; onClicked: win.ctl.cancel() }
            Btn {
                primary: true
                text: "Open"
                enabled: win.chosen !== ""
                onClicked: win.open(win.chosen)
            }
        }
    }
}
