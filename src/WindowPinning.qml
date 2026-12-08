import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 820
    height: 540
    minimumWidth: 640
    minimumHeight: 440
    visible: true
    title: qsTr("Porcupine — Window Pinning")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.foreground: theme.foreground
    Material.background: theme.background

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    onClosing: function(event) {
        if (windowPinning.busy)
            event.accepted = false
    }

    function reviewPin(pin) {
        if (picker.currentIndex >= 0 && !windowPinning.busy)
            windowPinning.preview(picker.currentValue, pin)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        WfTopBar {
            iconName: "pin"
            title: qsTr("Porcupine")

            Item { Layout.fillWidth: true }

            WfButton {
                iconName: "refresh"
                subtle: true
                compact: true
                tooltipText: qsTr("Refresh")
                shortcutHint: "Ctrl+R"
                enabled: !windowPinning.busy
                onClicked: windowPinning.refresh()
            }

            WfButton {
                iconName: "help"
                subtle: true
                compact: true
                tooltipText: qsTr("Keyboard shortcuts")
                shortcutHint: "F1"
                onClicked: help.opened ? help.close() : help.open()
            }
        }

        WfStageBackdrop {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.centerIn: parent
                width: Math.min(580, parent.width - 48)
                spacing: 14

                WfCard {
                    Layout.fillWidth: true
                    implicitHeight: pinCol.implicitHeight + 36
                    color: theme.background

                    ColumnLayout {
                        id: pinCol
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 12

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 12

                            Rectangle {
                                Layout.preferredWidth: 42
                                Layout.preferredHeight: 42
                                radius: Math.min(6, theme.radius)
                                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                                border.width: 1
                                border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.32)

                                WfIcon {
                                    anchors.centerIn: parent
                                    name: "pin"
                                    size: 19
                                    color: theme.accent
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2

                                Label {
                                    text: qsTr("Pin floating window across workspaces")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 16
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                }

                                Label {
                                    text: qsTr("Pinned windows float and stay visible across workspaces on their monitor. This is different from keeping a window on top only within one workspace.")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    color: theme.foreground
                                    opacity: 0.65
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                }
                            }
                        }

                        WfComboBox {
                            id: picker
                            objectName: "pinWindowPicker"
                            Layout.fillWidth: true
                            model: windowPinning.windows
                            textRole: "label"
                            valueRole: "address"
                            enabled: !windowPinning.busy
                        }

                        Label {
                            visible: picker.count === 0 && !windowPinning.busy
                            text: qsTr("No supported windows. Refresh after opening a normal application window.")
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            color: theme.foreground
                            opacity: 0.6
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                        }

                        Label {
                            visible: windowPinning.message.length > 0
                            text: windowPinning.message
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            color: theme.foreground
                            opacity: 0.85
                            Layout.fillWidth: true
                            wrapMode: Text.Wrap
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            WfButton {
                                iconName: "undo"
                                text: qsTr("Review restore")
                                shortcutHint: "Ctrl+Z"
                                enabled: !windowPinning.busy && windowPinning.canRestore
                                onClicked: windowPinning.previewRestore()
                            }

                            Item { Layout.fillWidth: true }

                            WfButton {
                                text: qsTr("Review unpin")
                                shortcutHint: "Ctrl+U"
                                enabled: !windowPinning.busy && picker.currentIndex >= 0
                                onClicked: win.reviewPin(false)
                            }

                            WfButton {
                                iconName: "pin"
                                primary: true
                                text: qsTr("Review pin")
                                shortcutHint: "Ctrl+P"
                                enabled: !windowPinning.busy && picker.currentIndex >= 0
                                onClicked: win.reviewPin(true)
                            }
                        }
                    }
                }
            }
        }

        WfStatusBar {
            statusText: windowPinning.busy ? qsTr("Working…") : (picker.count > 0 ? qsTr("Ready") : qsTr("Idle"))
            statusTone: picker.count > 0 ? "active" : "idle"
            message: qsTr("Each confirmed change saves one previous window state. Restore returns that window's pin state and floating geometry, or lets the compositor retile it.")

            WfButton {
                visible: windowPinning.busy
                iconName: "stop"
                compact: true
                danger: true
                text: qsTr("Cancel operation")
                onClicked: windowPinning.cancel()
            }
        }
    }

    Connections { target: windowPinning; function onReviewReady() { confirmation.open() } }

    WfDialog {
        id: confirmation
        objectName: "pinConfirmation"
        title: qsTr("Review pinning changes")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            text: windowPinning.review
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rtl
        }
        onAccepted: windowPinning.apply()
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rtl
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rtl
        heading: qsTr("Porcupine shortcuts")
        summary: qsTr("Pinning makes a normal window floating and visible across workspaces on its monitor. Confirmed changes save one session recovery record.")
        shortcuts: [
            { keys: "Ctrl+P", action: qsTr("Review pin") },
            { keys: "Ctrl+U", action: qsTr("Review unpin") },
            { keys: "Ctrl+Z", action: qsTr("Review restore") },
            { keys: "Ctrl+R", action: qsTr("Refresh") },
            { keys: "F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Escape / Ctrl+W", action: qsTr("Close") }
        ]
    }

    Shortcut { sequence: "Ctrl+P"; onActivated: win.reviewPin(true) }
    Shortcut { sequence: "Ctrl+U"; onActivated: win.reviewPin(false) }
    Shortcut { sequence: "Ctrl+Z"; enabled: !windowPinning.busy; onActivated: windowPinning.previewRestore() }
    Shortcut { sequence: "Ctrl+R"; enabled: !windowPinning.busy; onActivated: windowPinning.refresh() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Escape"; enabled: !confirmation.visible && !help.opened; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Component.onCompleted: windowPinning.refresh()
}
