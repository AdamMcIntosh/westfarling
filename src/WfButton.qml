import QtQuick
import QtQuick.Controls

// Shared Omarchy-styled control button: tonal or borderless at rest, solid
// theme accent for primary/selected states, crisp vector icon support, subtle
// press feedback, and plain-text themed tooltips.
AbstractButton {
    id: btn
    property string iconName: ""
    property string shortcutHint: ""
    property string tooltipText: ""
    property bool primary: false
    property bool selected: false
    property bool subtle: false
    property bool danger: false
    property bool compact: false
    property int iconSize: compact ? 14 : 15

    readonly property bool hasLabel: btn.text.length > 0
    readonly property bool hasIcon: btn.iconName.length > 0
    readonly property color activeFg: (btn.primary || btn.selected)
        ? theme.accentForeground
        : (btn.danger && btn.hovered && btn.enabled && theme.colors.red ? theme.colors.red : theme.foreground)

    implicitHeight: compact ? 28 : 32
    implicitWidth: Math.max(implicitHeight, contentRow.implicitWidth + (hasLabel ? (compact ? 18 : 22) : 0))
    focusPolicy: Qt.NoFocus
    hoverEnabled: true

    scale: btn.down && btn.enabled ? 0.97 : 1.0
    Behavior on scale { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }

    background: Rectangle {
        radius: Math.min(4, theme.radius)
        color: {
            if (btn.primary || btn.selected) {
                if (!btn.enabled)
                    return Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.38)
                return btn.down ? Qt.darker(theme.accent, 1.14)
                     : (btn.hovered ? Qt.lighter(theme.accent, theme.light ? 1.06 : 1.1) : theme.accent)
            }
            if (btn.danger && btn.hovered && btn.enabled && theme.colors.red) {
                return Qt.rgba(theme.colors.red.r, theme.colors.red.g, theme.colors.red.b, btn.down ? 0.22 : 0.13)
            }
            const restAlpha = btn.subtle ? 0.0 : (theme.light ? 0.06 : 0.055)
            const hoverAlpha = btn.subtle ? (theme.light ? 0.08 : 0.09) : (theme.light ? 0.11 : 0.11)
            const pressAlpha = theme.light ? 0.16 : 0.16
            const alpha = !btn.enabled ? (btn.subtle ? 0.0 : 0.025)
                        : (btn.down ? pressAlpha : (btn.hovered ? hoverAlpha : restAlpha))
            return Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, alpha)
        }
        border.width: (!btn.primary && !btn.selected && !btn.subtle) ? 1 : 0
        border.color: btn.danger && btn.hovered && btn.enabled && theme.colors.red
            ? Qt.rgba(theme.colors.red.r, theme.colors.red.g, theme.colors.red.b, 0.35)
            : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b,
                      !btn.enabled ? 0.05 : (btn.hovered ? 0.18 : 0.09))
        Behavior on color { ColorAnimation { duration: 100 } }
    }

    contentItem: Item {
        readonly property color color: btn.activeFg
        implicitWidth: contentRow.implicitWidth
        implicitHeight: contentRow.implicitHeight

        Row {
            id: contentRow
            anchors.centerIn: parent
            spacing: 6
            opacity: btn.enabled ? ((btn.subtle && !btn.hovered && !btn.selected && !btn.primary) ? 0.82 : 1.0) : 0.36

            WfIcon {
                visible: btn.hasIcon
                anchors.verticalCenter: parent.verticalCenter
                name: btn.iconName
                size: btn.iconSize
                color: btn.activeFg
            }

            Label {
                visible: btn.hasLabel
                anchors.verticalCenter: parent.verticalCenter
                text: btn.text
                textFormat: Text.PlainText
                font.pixelSize: btn.compact ? 12 : 13
                font.weight: (btn.primary || btn.selected) ? Font.DemiBold : Font.Medium
                color: btn.activeFg
            }
        }
    }

    ToolTip {
        id: tip
        readonly property string fullTip: btn.tooltipText.length > 0
            ? (btn.shortcutHint.length > 0 ? btn.tooltipText + "  [" + btn.shortcutHint + "]" : btn.tooltipText)
            : (btn.shortcutHint.length > 0 && btn.hasLabel ? btn.text + "  [" + btn.shortcutHint + "]" : "")
        visible: btn.hovered && fullTip.length > 0
        delay: 350
        padding: 7
        background: Rectangle {
            color: theme.background
            border.width: 1
            border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.2)
            radius: Math.min(4, theme.radius)
        }
        contentItem: Label {
            text: tip.fullTip
            textFormat: Text.PlainText
            font.pixelSize: 12
            color: theme.foreground
        }
    }
}
