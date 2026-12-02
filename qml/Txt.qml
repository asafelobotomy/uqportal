import QtQuick

// Body text in the theme; `muted` for secondary text, `small` for the smaller size.
Text {
    property bool muted: false
    property bool small: false
    color: muted ? Theme.textMuted : Theme.text
    font.family: Theme.fontUi
    font.pointSize: small ? Theme.smallSize : Theme.bodySize
    elide: Text.ElideRight
    verticalAlignment: Text.AlignVCenter
}
