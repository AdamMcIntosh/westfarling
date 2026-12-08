import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Unified 36px studio footer bar with a live/active/idle LED pill, optional
// metadata readout, elided status message, and trailing control slot.
Rectangle {
    id: footer
    property string statusText: ""
    // "idle", "active", "live", "warning", "error"
    property string statusTone: "idle"
    property string metaText: ""
    property string message: ""
    property string messageObjectName: ""
    default property alias trailing: trailingRow.data

    Layout.fillWidth: true
    Layout.preferredHeight: 36
    implicitHeight: 36
    color: theme.background

    readonly property color toneColor: {
        if (statusTone === "live" || statusTone === "error")
            return theme.colors.red || "#ef4444"
        if (statusTone === "warning")
            return theme.colors.yellow || "#e0af68"
        if (statusTone === "active")
            return theme.accent
        return Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.35)
    }

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 1
        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.09)
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 10

        Rectangle {
            visible: footer.statusText.length > 0
            implicitWidth: pillRow.implicitWidth + 16
            implicitHeight: 22
            radius: Math.min(4, theme.radius)
            color: (footer.statusTone === "live" || footer.statusTone === "error")
                ? Qt.rgba(footer.toneColor.r, footer.toneColor.g, footer.toneColor.b, 0.14)
                : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.055)

            Row {
                id: pillRow
                anchors.centerIn: parent
                spacing: 6

                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    width: 7
                    height: 7
                    radius: 3.5
                    color: footer.toneColor
                }

                Label {
                    anchors.verticalCenter: parent.verticalCenter
                    text: footer.statusText
                    textFormat: Text.PlainText
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    color: (footer.statusTone === "live" || footer.statusTone === "error")
                        ? footer.toneColor
                        : theme.foreground
                }
            }
        }

        Label {
            visible: footer.metaText.length > 0
            text: footer.metaText
            textFormat: Text.PlainText
            font.pixelSize: 12
            color: theme.foreground
            opacity: 0.62
        }

        Label {
            objectName: footer.messageObjectName
            Layout.fillWidth: true
            text: footer.message
            textFormat: Text.PlainText
            font.pixelSize: 12
            color: footer.statusTone === "error" ? (theme.colors.red || "#ef4444") : theme.foreground
            opacity: footer.statusTone === "error" ? 0.95 : 0.72
            elide: Text.ElideRight
            maximumLineCount: 1
        }

        RowLayout {
            id: trailingRow
            spacing: 6
        }
    }
}
