import QtQuick
import QtQuick.Controls

// Studio text field without Material's floating placeholder collision, keeping
// full QQuickTextField compatibility for keyboard focus, RTL, and test access.
TextField {
    id: field
    implicitHeight: 36
    leftPadding: 12
    rightPadding: 12
    topPadding: 7
    bottomPadding: 7
    font.pixelSize: 13
    color: theme.foreground
    placeholderTextColor: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.45)
    selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
    selectedTextColor: theme.foreground
    selectByMouse: true
    verticalAlignment: TextInput.AlignVCenter

    background: Rectangle {
        radius: Math.min(4, theme.radius)
        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b,
                       field.activeFocus ? (theme.light ? 0.07 : 0.065) : (theme.light ? 0.045 : 0.04))
        border.width: field.activeFocus ? 1.5 : 1
        border.color: field.activeFocus
            ? theme.accent
            : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b,
                      field.hovered && field.enabled ? 0.2 : 0.11)
    }
}
