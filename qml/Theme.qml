pragma Singleton
import QtQuick
import UqPortal

// Every colour, radius, font and speed the dialogs use: uQ's shared theme base (UqThemeBase.qml,
// vendored unchanged from uQ's native/uq-consts). On uQ it follows uQ's theme live; elsewhere it
// is uQ's Graphite palette.
UqThemeBase {
    tokens: App.theme.tokens

    // A selected row: the accent, soft enough that the row's text stays the theme's own.
    readonly property color selection: Qt.alpha(accent, dark ? 0.28 : 0.22)
    readonly property color hover: Qt.alpha(text, 0.06)
}
