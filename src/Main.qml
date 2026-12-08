import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 960
    height: 700
    minimumWidth: 740
    minimumHeight: 580
    visible: true
    title: "Westfarthing"
    onClosing: backend.stop()
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; onActivated: Qt.quit() }

    function endTime() {
        const language = translator.language
        return backend.endsAt.toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
    }
    function toggleAwake() {
        if (backend.active || backend.busy)
            backend.stop()
        else
            backend.start([1800, 3600, 7200, 0][duration.currentIndex])
    }
    Shortcut { sequence: "Space"; enabled: !help.opened && !duration.popup.visible; onActivated: win.toggleAwake() }

    component NavItem: AbstractButton {
        id: nav
        property string iconName: ""
        property bool activeItem: false
        Layout.fillWidth: true
        implicitHeight: 34
        hoverEnabled: true
        focusPolicy: Qt.NoFocus

        background: Rectangle {
            radius: Math.min(4, theme.radius)
            color: nav.activeItem
                ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b,
                          nav.down ? 0.12 : (nav.hovered ? 0.065 : 0.0))
            border.width: nav.activeItem ? 1 : 0
            border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.38)
        }

        contentItem: RowLayout {
            spacing: 10

            Item { Layout.preferredWidth: 2 }

            WfIcon {
                name: nav.iconName
                size: 15
                color: nav.activeItem ? theme.accent : theme.foreground
                opacity: nav.activeItem || nav.hovered ? 1.0 : 0.72
            }

            Label {
                Layout.fillWidth: true
                text: nav.text
                textFormat: Text.PlainText
                font.pixelSize: 13
                font.weight: nav.activeItem ? Font.DemiBold : Font.Normal
                color: nav.activeItem ? theme.accent : theme.foreground
                elide: Text.ElideRight
            }

            Item { Layout.preferredWidth: 2 }
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            WfTopBar {
                iconName: "owl"
                title: "Westfarthing"
                subtitle: qsTr("Small tools. More control.")

                Item { Layout.fillWidth: true }

                WfButton {
                    iconName: "help"
                    subtle: true
                    tooltipText: qsTr("Show or hide the shortcuts")
                    shortcutHint: "?"
                    onClicked: help.opened ? help.close() : help.open()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // Left suite navigation rail.
                Rectangle {
                    Layout.preferredWidth: 236
                    Layout.fillHeight: true
                    color: theme.background

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 4

                        NavItem {
                            iconName: "owl"
                            text: qsTr("Owl")
                            activeItem: true
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 1
                            Layout.topMargin: 4
                            Layout.bottomMargin: 4
                            color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08)
                        }

                        NavItem { iconName: "pen"; text: qsTr("Otter — Bulk Rename"); onClicked: renameAction.trigger() }
                        NavItem { iconName: "shield"; text: qsTr("Falcon — File Inspector"); onClicked: inspectorAction.trigger() }
                        NavItem { iconName: "clipboard"; text: qsTr("Raccoon — Clipboard Tools"); onClicked: clipboardAction.trigger() }
                        NavItem { iconName: "droplet"; text: qsTr("Chameleon — Color Picker"); onClicked: colorsAction.trigger() }
                        NavItem { iconName: "file"; text: qsTr("Beaver — File Templates"); onClicked: templatesAction.trigger() }
                        NavItem { iconName: "image"; text: qsTr("Pufferfish — Image Resizer"); onClicked: resizeAction.trigger() }
                        NavItem { iconName: "eye"; text: qsTr("Lynx — Quick Preview"); onClicked: previewAction.trigger() }

                        Item { Layout.fillHeight: true }

                        Label {
                            Layout.fillWidth: true
                            Layout.leftMargin: 6
                            Layout.rightMargin: 6
                            text: qsTr("Keyboard shortcuts: ?")
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            color: theme.foreground
                            opacity: 0.5
                            wrapMode: Text.Wrap
                        }
                    }

                    Rectangle {
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.right: parent.right
                        width: 1
                        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.09)
                    }
                }

                // Right Owl studio stage.
                WfStageBackdrop {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.centerIn: parent
                        width: Math.min(500, parent.width - 48)
                        spacing: 16

                        WfCard {
                            Layout.fillWidth: true
                            implicitHeight: owlCardCol.implicitHeight + 44
                            accented: backend.active

                            ColumnLayout {
                                id: owlCardCol
                                anchors.fill: parent
                                anchors.margins: 22
                                spacing: 14

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 14

                                    Rectangle {
                                        Layout.preferredWidth: 48
                                        Layout.preferredHeight: 48
                                        radius: Math.min(6, theme.radius)
                                        color: backend.active
                                            ? theme.accent
                                            : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08)

                                        WfIcon {
                                            anchors.centerIn: parent
                                            name: "owl"
                                            size: 22
                                            color: backend.active ? theme.accentForeground : theme.foreground
                                        }
                                    }

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2

                                        Label {
                                            text: qsTr("Owl")
                                            textFormat: Text.PlainText
                                            font.pixelSize: 22
                                            font.weight: Font.DemiBold
                                            color: theme.foreground
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            text: qsTr("Keep watch while you work.")
                                            textFormat: Text.PlainText
                                            font.pixelSize: 13
                                            color: theme.foreground
                                            opacity: 0.68
                                            wrapMode: Text.Wrap
                                        }
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    implicitHeight: statusBox.implicitHeight + 24
                                    radius: Math.min(4, theme.radius)
                                    color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, theme.light ? 0.05 : 0.055)
                                    border.width: 1
                                    border.color: backend.active
                                        ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                        : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.09)

                                    ColumnLayout {
                                        id: statusBox
                                        anchors.fill: parent
                                        anchors.margins: 12
                                        spacing: 4

                                        RowLayout {
                                            spacing: 8

                                            Rectangle {
                                                Layout.preferredWidth: 8
                                                Layout.preferredHeight: 8
                                                radius: 4
                                                color: backend.active
                                                    ? theme.accent
                                                    : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.35)
                                            }

                                            Label {
                                                objectName: "status"
                                                text: backend.busy
                                                    ? qsTr("Starting…")
                                                    : (backend.active ? qsTr("Keeping watch") : qsTr("Owl is off"))
                                                textFormat: Text.PlainText
                                                font.pixelSize: 16
                                                font.weight: Font.DemiBold
                                                color: backend.active ? theme.accent : theme.foreground
                                            }
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            wrapMode: Text.Wrap
                                            textFormat: Text.PlainText
                                            font.pixelSize: 12
                                            text: backend.active
                                                ? (isNaN(backend.endsAt.getTime())
                                                    ? qsTr("Until you stop or close Westfarthing")
                                                    : qsTr("Ends at %1").arg(win.endTime()))
                                                : qsTr("Your existing desktop idle settings apply.")
                                            color: theme.foreground
                                            opacity: 0.68
                                        }
                                    }
                                }

                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    Label {
                                        text: qsTr("Session duration")
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                        color: theme.foreground
                                        opacity: 0.8
                                    }

                                    WfComboBox {
                                        id: duration
                                        objectName: "duration"
                                        Layout.fillWidth: true
                                        enabled: !backend.active && !backend.busy
                                        model: [qsTr("30 minutes"), qsTr("1 hour"), qsTr("2 hours"), qsTr("Indefinitely")]
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    lineHeight: 1.25
                                    opacity: 0.64
                                    color: theme.foreground
                                    text: qsTr("Pauses automatic locking and the screensaver. Manual lock and suspend still work. Keep this window open for the session.")
                                }

                                Label {
                                    objectName: "error"
                                    visible: text.length > 0
                                    text: backend.error
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    color: theme.colors.red || "#ef4444"
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                }

                                WfButton {
                                    id: awakeButton
                                    objectName: "awakeButton"
                                    Layout.fillWidth: true
                                    implicitHeight: 38
                                    iconName: backend.active || backend.busy ? "stop" : "owl"
                                    text: backend.active || backend.busy ? qsTr("Stop Owl") : qsTr("Start Owl")
                                    shortcutHint: "Space"
                                    primary: true
                                    onClicked: win.toggleAwake()
                                }
                            }
                        }
                    }
                }
            }

            WfStatusBar {
                statusText: backend.busy ? qsTr("Starting…") : (backend.active ? qsTr("Keeping watch") : qsTr("Owl is off"))
                statusTone: backend.active ? "active" : "idle"
                message: qsTr("Space to start or stop")
            }
        }
    }

    WfHelpOverlay {
        id: help
        objectName: "help"
        rtl: win.rightToLeft
        heading: "Westfarthing"
        shortcuts: [
            { keys: "Space", action: qsTr("Start or stop Owl") },
            { keys: "?", action: qsTr("Show or hide the shortcuts") },
            { keys: "Q", action: qsTr("Quit") }
        ]
    }
}
