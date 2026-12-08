import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Structured keyboard-shortcut and tool-overview modal that replaces prose walls
// with scannable keycap rows and mirrors cleanly for RTL languages.
Popup {
    id: sheet
    property string heading: ""
    property string summary: ""
    property var shortcuts: []
    property bool rtl: false

    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    padding: 24
    width: Math.min(580, parent ? parent.width - 48 : 580)

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, theme.light ? 0.28 : 0.52)
    }

    background: Rectangle {
        color: theme.background
        radius: theme.radius
        border.width: 1
        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.16)
    }

    contentItem: ColumnLayout {
        LayoutMirroring.enabled: sheet.rtl
        LayoutMirroring.childrenInherit: true
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Label {
                Layout.fillWidth: true
                text: sheet.heading
                textFormat: Text.PlainText
                font.pixelSize: 18
                font.bold: true
                color: theme.foreground
                wrapMode: Text.Wrap
            }

            WfButton {
                iconName: "close"
                subtle: true
                compact: true
                onClicked: sheet.close()
            }
        }

        Label {
            visible: sheet.summary.length > 0
            Layout.fillWidth: true
            text: sheet.summary
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font.pixelSize: 13
            lineHeight: 1.25
            color: theme.foreground
            opacity: 0.72
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.1)
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8

            Repeater {
                model: sheet.shortcuts
                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 16

                    Rectangle {
                        Layout.preferredWidth: 148
                        implicitHeight: Math.max(24, keyText.implicitHeight + 8)
                        radius: Math.min(4, theme.radius)
                        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, theme.light ? 0.06 : 0.065)
                        border.width: 1
                        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)

                        Label {
                            id: keyText
                            anchors.fill: parent
                            anchors.leftMargin: 10
                            anchors.rightMargin: 10
                            verticalAlignment: Text.AlignVCenter
                            horizontalAlignment: Text.AlignHCenter
                            text: modelData.keys || ""
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                            color: theme.accent
                            wrapMode: Text.Wrap
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        text: modelData.action || ""
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.pixelSize: 13
                        color: theme.foreground
                        opacity: 0.88
                    }
                }
            }
        }
    }
}
