import QtQuick
import UqPortal

// Drag on empty space in the file list draws a band, and the files it touches are picked (Ctrl or
// Shift adds them to what was picked). Near the top or bottom edge the list scrolls on. A plain
// click on empty space picks nothing. It lies under the list, so only presses that no row takes
// reach it.
MouseArea {
    id: band
    required property ListView view
    required property var pane
    /// The list's screen rows (RowModel), which say which files a band touches.
    required property var rows
    /// Where the band's rectangle is drawn (above the list).
    required property Item over
    acceptedButtons: Qt.LeftButton
    property point from
    property point to
    property bool drawing: false
    property var base: ({})
    property real lastY: 0

    function contentPoint(x, y) { return mapToItem(view.contentItem, x, y); }
    function update() {
        const s = Object.assign({}, base);
        for (const r of rows.filesIn(from.x, from.y, to.x, to.y, pane.cellW, pane.cellH, pane.headH))
            s[r] = true;
        pane.dialog.selected = s;
    }
    onPressed: m => {
        view.forceActiveFocus();
        from = contentPoint(m.x, m.y);
        to = from;
        drawing = false;
        const add = m.modifiers & (Qt.ControlModifier | Qt.ShiftModifier);
        if (!add)
            pane.dialog.clearSelection();
        base = add ? Object.assign({}, pane.dialog.selected) : {};
    }
    onPositionChanged: m => {
        lastY = m.y;
        to = contentPoint(m.x, m.y);
        if (!drawing && Math.abs(to.x - from.x) + Math.abs(to.y - from.y) < 6)
            return;
        drawing = true;
        update();
    }
    onReleased: drawing = false
    onCanceled: drawing = false

    Timer {
        interval: 30
        repeat: true
        running: band.drawing && (band.lastY < 24 || band.lastY > band.height - 24)
        onTriggered: {
            const v = band.view;
            const step = band.lastY < 24 ? -16 : 16;
            const most = Math.max(v.originY, v.originY + v.contentHeight - v.height);
            v.contentY = Math.max(v.originY, Math.min(most, v.contentY + step));
            band.to = band.contentPoint(band.mouseX, band.mouseY);
            band.update();
        }
    }

    Rectangle {
        parent: band.over
        z: 10
        visible: band.drawing
        // contentY is read so the band follows the list as it scrolls.
        readonly property point a: band.view.contentY, band.view.contentItem.mapToItem(band.over, band.from.x, band.from.y)
        readonly property point b: band.view.contentY, band.view.contentItem.mapToItem(band.over, band.to.x, band.to.y)
        x: Math.min(a.x, b.x)
        y: Math.max(band.view.y, Math.min(a.y, b.y))
        width: Math.abs(b.x - a.x)
        height: Math.min(Math.max(a.y, b.y), band.view.y + band.view.height) - y
        color: Qt.alpha(Theme.accent, 0.18)
        // A text-coloured edge, so it shows over picked (accent) rows too.
        border.color: Qt.alpha(Theme.text, 0.6)
        border.width: 1
        radius: 3
    }
}
