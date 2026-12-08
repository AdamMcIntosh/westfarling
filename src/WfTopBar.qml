import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Unified 52px top studio bar for Westfarthing tool windows. Supports a subtle
// leading tool badge + title, flexible action slots, and automatic horizontal
// scrolling only when tiled narrower than its controls' natural width.
Rectangle {
    id: bar
    property string iconName: ""
    property string title: ""
    property string subtitle: ""
    default property alias actions: actionRow.data

    Layout.fillWidth: true
    Layout.preferredHeight: 52
    implicitHeight: 52
    color: theme.background

    Flickable {
        id: barFlick
        anchors.fill: parent
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        contentWidth: Math.max(width, innerRow.implicitWidth)
        contentHeight: height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.HorizontalFlick
        interactive: innerRow.implicitWidth > width

        RowLayout {
            id: innerRow
            width: Math.max(barFlick.width, implicitWidth)
            height: barFlick.height
            spacing: 10

            Row {
                visible: bar.iconName.length > 0 || bar.title.length > 0
                spacing: 8
                Layout.alignment: Qt.AlignVCenter

                Rectangle {
                    visible: bar.iconName.length > 0
                    anchors.verticalCenter: parent.verticalCenter
                    width: 28
                    height: 28
                    radius: Math.min(4, theme.radius)
                    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                    border.width: 1
                    border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.3)

                    WfIcon {
                        anchors.centerIn: parent
                        name: bar.iconName
                        size: 15
                        color: theme.accent
                    }
                }

                Column {
                    visible: bar.title.length > 0
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 0

                    Label {
                        text: bar.title
                        textFormat: Text.PlainText
                        font.pixelSize: 14
                        font.weight: Font.DemiBold
                        color: theme.foreground
                    }

                    Label {
                        visible: bar.subtitle.length > 0
                        text: bar.subtitle
                        textFormat: Text.PlainText
                        font.pixelSize: 11
                        color: theme.foreground
                        opacity: 0.56
                    }
                }
            }

            RowLayout {
                id: actionRow
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: 6
            }
        }
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.09)
    }
}
