import QtQuick
import QtQuick.Controls

// A text field in the theme.
TextField {
    id: field
    implicitHeight: 34
    color: Theme.text
    placeholderTextColor: Theme.textMuted
    selectionColor: Theme.accent
    selectedTextColor: Theme.accentText
    font.family: Theme.fontUi
    font.pointSize: Theme.bodySize
    leftPadding: 10
    rightPadding: 10
    background: Rectangle {
        radius: Theme.radiusControl
        color: Theme.surface
        border.color: field.activeFocus ? Theme.accent : Qt.alpha(Theme.border, 0.7)
        border.width: field.activeFocus ? 2 : 1
    }
}
