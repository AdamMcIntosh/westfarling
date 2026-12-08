import QtQuick
import QtQuick.Controls

// Compact 34px studio SpinBox with clean tonal +/- segments.
SpinBox {
    id: spin
    implicitHeight: 34
    implicitWidth: 124
    leftPadding: 32
    rightPadding: 32
    topPadding: 4
    bottomPadding: 4
    font.pixelSize: 13
    editable: true

    contentItem: TextInput {
        text: spin.textFromValue(spin.value, spin.locale)
        font: spin.font
        color: theme.foreground
        selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
        selectedTextColor: theme.foreground
        horizontalAlignment: Qt.AlignHCenter
        verticalAlignment: Qt.AlignVCenter
        readOnly: !spin.editable
        validator: spin.validator
        inputMethodHints: Qt.ImhFormattedNumbersOnly
    }

    down.indicator: Rectangle {
        x: spin.mirrored ? parent.width - width : 0
        width: 28
        height: parent.height
        radius: Math.min(4, theme.radius)
        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b,
                       spin.down.pressed ? 0.15 : (spin.down.hovered ? 0.08 : 0.0))

        WfIcon {
            anchors.centerIn: parent
            name: "minus"
            size: 12
            color: theme.foreground
            opacity: spin.enabled && spin.value > spin.from ? 0.85 : 0.3
        }
    }

    up.indicator: Rectangle {
        x: spin.mirrored ? 0 : parent.width - width
        width: 28
        height: parent.height
        radius: Math.min(4, theme.radius)
        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b,
                       spin.up.pressed ? 0.15 : (spin.up.hovered ? 0.08 : 0.0))

        WfIcon {
            anchors.centerIn: parent
            name: "plus"
            size: 12
            color: theme.foreground
            opacity: spin.enabled && spin.value < spin.to ? 0.85 : 0.3
        }
    }

    background: Rectangle {
        implicitHeight: 34
        radius: Math.min(4, theme.radius)
        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, theme.light ? 0.05 : 0.045)
        border.width: spin.activeFocus ? 1.5 : 1
        border.color: spin.activeFocus
            ? theme.accent
            : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.11)
    }
}
