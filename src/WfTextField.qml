import QtQuick
import QtQuick.Templates as T

// Studio text field built directly on QtQuick.Templates.TextField (QQuickTextField)
// so Material's FloatingPlaceholderText never floats onto the top border when
// text is non-empty or focused, while preserving full keyboard, RTL, and test compatibility.
T.TextField {
    id: field
    implicitWidth: Math.max(120, implicitBackgroundWidth + leftInset + rightInset)
    implicitHeight: 36
    clip: true
    leftPadding: 12
    rightPadding: 12
    topPadding: 7
    bottomPadding: 7
    font.pixelSize: 13
    color: theme.foreground
    opacity: enabled ? 1.0 : 0.48
    placeholderTextColor: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.45)
    selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
    selectedTextColor: theme.foreground
    selectByMouse: true
    verticalAlignment: TextInput.AlignVCenter

    Text {
        id: placeholderLabel
        x: field.leftPadding
        y: field.topPadding
        width: field.width - (field.leftPadding + field.rightPadding)
        height: field.height - (field.topPadding + field.bottomPadding)
        text: field.placeholderText
        textFormat: Text.PlainText
        font: field.font
        color: field.placeholderTextColor
        verticalAlignment: field.verticalAlignment
        horizontalAlignment: field.effectiveHorizontalAlignment
        elide: Text.ElideRight
        visible: !field.length && !field.preeditText && (!field.activeFocus || field.horizontalAlignment !== Qt.AlignHCenter)
    }

    background: Rectangle {
        implicitWidth: 120
        implicitHeight: 36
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
