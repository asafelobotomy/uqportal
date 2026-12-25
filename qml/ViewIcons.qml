import QtQuick
import QtQuick.Controls
import UqPortal

// A few choices as icons in a row: how files are shown, the window's layout, zoom. The one in
// effect is solid, the one under the pointer or the keyboard seen through (UqPick). The icons are
// drawn here, in the text's colour, so they look right on every fill and in every icon theme.
// The view menu holds them in a menu row, which moves `at` with the arrows; elsewhere Tab
// reaches each (`tabs`).
Row {
    id: icons
    /// [{icon, name, keys, on, act}]: `icon` is one of the drawings below, `on` whether it is the
    /// choice in effect (left out for a plain button), `act` what a press does.
    property var choices: []
    /// The one the keyboard is on (-1: none).
    property int at: -1
    property bool tabs: false
    spacing: 4

    Repeater {
        // By number, so a change of choice repaints the buttons rather than making new ones.
        model: icons.choices.length
        AbstractButton {
            id: btn
            required property int index
            readonly property var choice: icons.choices[index] || ({})
            objectName: "view-" + choice.icon
            width: 38
            height: 32
            hoverEnabled: true
            focusPolicy: icons.tabs ? Qt.StrongFocus : Qt.NoFocus
            Accessible.name: choice.name || ""
            Accessible.checkable: choice.on !== undefined
            Accessible.checked: !!choice.on
            ToolTip.visible: hovered || visualFocus || icons.at === index
            ToolTip.delay: 500
            ToolTip.text: (choice.name || "") + (choice.keys ? " (" + choice.keys + ")" : "")
            Keys.onReturnPressed: choice.act()
            Keys.onEnterPressed: choice.act()
            onClicked: choice.act()
            background: UqPick {
                id: pick
                selected: !!btn.choice.on
                hovered: btn.hovered
                focused: btn.visualFocus || icons.at === btn.index
            }
            contentItem: Item {
                Canvas {
                    id: art
                    anchors.centerIn: parent
                    width: 20
                    height: 20
                    readonly property color ink: pick.ink
                    readonly property string kind: btn.choice.icon || ""
                    onInkChanged: requestPaint()
                    onKindChanged: requestPaint()
                    onPaint: {
                        const c = getContext("2d");
                        c.reset();
                        c.strokeStyle = c.fillStyle = art.ink;
                        c.lineWidth = 1.6;
                        c.lineCap = c.lineJoin = "round";
                        const box = (x, y, w, h) => { c.beginPath(); c.roundedRect(x, y, w, h, 1.5, 1.5); c.stroke(); };
                        const line = (x1, y1, x2, y2) => { c.beginPath(); c.moveTo(x1, y1); c.lineTo(x2, y2); c.stroke(); };
                        switch (kind) {
                        case "list":
                            for (const y of [4.5, 10, 15.5]) {
                                c.fillRect(2, y - 1.3, 2.6, 2.6);
                                line(8, y, 17.5, y);
                            }
                            break;
                        case "grid":
                            for (const p of [[2.5, 2.5], [11.5, 2.5], [2.5, 11.5], [11.5, 11.5]])
                                box(p[0], p[1], 6, 6);
                            break;
                        case "columns":
                            box(2, 3, 16, 14);
                            line(7.3, 3, 7.3, 17);
                            line(12.7, 3, 12.7, 17);
                            break;
                        case "split":
                            box(2, 3, 7, 14);
                            box(11, 3, 7, 14);
                            break;
                        case "tree":
                            line(4, 3, 4, 15.5);
                            for (const y of [9, 15.5]) {
                                line(4, y, 8, y);
                                box(10, y - 2, 7.5, 4);
                            }
                            c.fillRect(2.5, 2, 9, 2.4);
                            break;
                        default: // smaller, bigger
                            c.beginPath();
                            c.arc(8.5, 8.5, 6, 0, 2 * Math.PI);
                            c.stroke();
                            line(13, 13, 17.5, 17.5);
                            line(5.8, 8.5, 11.2, 8.5);
                            if (kind === "bigger")
                                line(8.5, 5.8, 8.5, 11.2);
                        }
                    }
                }
            }
        }
    }
}
