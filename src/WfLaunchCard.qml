import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Interactive action card for empty-state launchpads across Westfarthing tools.
Rectangle {
    id: card
    property string iconName: ""
    property string title: ""
    property string subtitle: ""
    property string badge: ""
    property bool emphasized: false
    property bool enabledCard: true
    signal clicked()

    implicitWidth: 210
    implicitHeight: cardColumn.implicitHeight + 32
    radius: theme.radius
    opacity: card.enabledCard ? 1.0 : 0.45

    readonly property bool hot: hit.containsMouse && card.enabledCard
    scale: hit.pressed && card.enabledCard ? 0.985 : 1.0
    Behavior on scale { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }

    color: {
        if (card.emphasized) {
            return Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b,
                           hit.pressed ? 0.18 : (card.hot ? 0.13 : 0.08))
        }
        return Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b,
                       hit.pressed ? 0.11 : (card.hot ? 0.075 : (theme.light ? 0.045 : 0.04)))
    }
    border.width: 1
    border.color: {
        if (card.emphasized) {
            return Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, card.hot ? 0.65 : 0.35)
        }
        return Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, card.hot ? 0.24 : 0.1)
    }
    Behavior on color { ColorAnimation { duration: 120 } }
    Behavior on border.color { ColorAnimation { duration: 120 } }

    ColumnLayout {
        id: cardColumn
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 16
        spacing: 10

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                Layout.preferredWidth: 34
                Layout.preferredHeight: 34
                radius: Math.min(4, theme.radius)
                color: card.emphasized
                    ? theme.accent
                    : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, theme.light ? 0.08 : 0.09)

                WfIcon {
                    anchors.centerIn: parent
                    name: card.iconName
                    size: 17
                    color: card.emphasized ? theme.accentForeground : theme.foreground
                }
            }

            Item { Layout.fillWidth: true }

            Rectangle {
                visible: card.badge.length > 0
                implicitWidth: badgeText.implicitWidth + 12
                implicitHeight: 20
                radius: Math.min(4, theme.radius)
                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08)

                Label {
                    id: badgeText
                    anchors.centerIn: parent
                    text: card.badge
                    textFormat: Text.PlainText
                    font.pixelSize: 11
                    color: theme.foreground
                    opacity: 0.72
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Label {
                Layout.fillWidth: true
                text: card.title
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.pixelSize: 14
                font.weight: Font.DemiBold
                color: theme.foreground
            }

            Label {
                Layout.fillWidth: true
                text: card.subtitle
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.pixelSize: 12
                lineHeight: 1.2
                color: theme.foreground
                opacity: 0.66
            }
        }
    }

    MouseArea {
        id: hit
        anchors.fill: parent
        hoverEnabled: true
        enabled: card.enabledCard
        cursorShape: card.enabledCard ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: card.clicked()
    }
}
