import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 940
    height: 720
    minimumWidth: 740
    minimumHeight: 580
    visible: true
    title: qsTr("Wren — Keyboard Manager")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    property bool allowClose: false
    property string pendingAction: ""
    property string pendingFile: ""

    onClosing: function(event) {
        if (keyboardManager.busy || keyboardManager.trial) {
            event.accepted = false
            if (!keyboardManager.busy)
                keyboardManager.revert()
        } else if (keyboardManager.dirty && !allowClose) {
            event.accepted = false
            pendingAction = "close"
            discard.open()
        }
    }

    function readCurrent() {
        if (keyboardManager.dirty) {
            pendingAction = "refresh"
            discard.open()
        } else {
            keyboardManager.refresh()
        }
    }
    function loadProfile() {
        pendingFile = profiles.currentValue
        if (keyboardManager.dirty) {
            pendingAction = "load"
            discard.open()
        } else {
            keyboardManager.load(pendingFile)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        WfTopBar {
            iconName: "keyboard"
            title: qsTr("Wren")

            WfComboBox {
                id: profiles
                Layout.preferredWidth: 170
                model: keyboardManager.profiles
                textRole: "name"
                valueRole: "file"
                enabled: !keyboardManager.busy && !keyboardManager.trial
            }

            WfButton {
                compact: true
                text: qsTr("Load profile")
                enabled: !keyboardManager.busy && !keyboardManager.trial && profiles.currentIndex >= 0
                onClicked: win.loadProfile()
            }

            WfTextField {
                id: profileName
                Layout.preferredWidth: 165
                implicitHeight: 32
                placeholderText: qsTr("Profile name")
                maximumLength: 80
                enabled: !keyboardManager.busy && !keyboardManager.trial
            }

            WfButton {
                iconName: "save"
                compact: true
                text: qsTr("Save new copy")
                enabled: !keyboardManager.busy && !keyboardManager.trial
                onClicked: keyboardManager.save(profileName.text)
            }

            Item { Layout.fillWidth: true }

            WfButton {
                iconName: "refresh"
                subtle: true
                compact: true
                tooltipText: qsTr("Read current settings")
                shortcutHint: "Ctrl+R"
                enabled: !keyboardManager.busy && !keyboardManager.trial
                onClicked: win.readCurrent()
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

            ScrollView {
                id: formScroll
                anchors.fill: parent
                anchors.margins: 16
                clip: true
                contentWidth: availableWidth

                ColumnLayout {
                    width: formScroll.availableWidth
                    spacing: 14

                    WfCard {
                        Layout.fillWidth: true
                        implicitHeight: xkbCol.implicitHeight + 32
                        color: theme.background
                        accented: keyboardManager.trial

                        ColumnLayout {
                            id: xkbCol
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 12

                            GridLayout {
                                columns: 2
                                columnSpacing: 12
                                rowSpacing: 10
                                Layout.fillWidth: true
                                enabled: !keyboardManager.busy && !keyboardManager.trial

                                WfTextField {
                                    objectName: "keyboardLayouts"
                                    Layout.fillWidth: true
                                    placeholderText: qsTr("Layouts (for example us,dk)")
                                    text: keyboardManager.settings.kb_layout || ""
                                    onTextEdited: keyboardManager.set("kb_layout", text)
                                }

                                WfTextField {
                                    Layout.fillWidth: true
                                    placeholderText: qsTr("Variants (comma-separated)")
                                    text: keyboardManager.settings.kb_variant || ""
                                    onTextEdited: keyboardManager.set("kb_variant", text)
                                }

                                WfTextField {
                                    Layout.fillWidth: true
                                    Layout.columnSpan: 2
                                    placeholderText: qsTr("XKB options (comma-separated)")
                                    text: keyboardManager.settings.kb_options || ""
                                    onTextEdited: keyboardManager.set("kb_options", text)
                                }

                                WfTextField {
                                    Layout.fillWidth: true
                                    placeholderText: qsTr("Keyboard model (empty uses default)")
                                    text: keyboardManager.settings.kb_model || ""
                                    onTextEdited: keyboardManager.set("kb_model", text)
                                }

                                WfTextField {
                                    Layout.fillWidth: true
                                    placeholderText: qsTr("Rules (empty uses default)")
                                    text: keyboardManager.settings.kb_rules || ""
                                    onTextEdited: keyboardManager.set("kb_rules", text)
                                }

                                Label { text: qsTr("Caps Lock preset"); textFormat: Text.PlainText; font.pixelSize: 13; color: theme.foreground }
                                WfComboBox {
                                    Layout.fillWidth: true
                                    model: [
                                        qsTr("Choose a preset"),
                                        qsTr("Normal Caps Lock"),
                                        qsTr("Caps Lock as Escape"),
                                        qsTr("Caps Lock as Ctrl"),
                                        qsTr("Swap Caps Lock and Ctrl")
                                    ]
                                    onActivated: {
                                        keyboardManager.capsMode(currentIndex)
                                        currentIndex = 0
                                    }
                                }

                                Label { text: qsTr("Repeat rate (per second)"); textFormat: Text.PlainText; font.pixelSize: 13; color: theme.foreground }
                                WfSpinBox {
                                    from: 1
                                    to: 100
                                    value: keyboardManager.settings.repeat_rate || 40
                                    onValueModified: keyboardManager.set("repeat_rate", value)
                                }

                                Label { text: qsTr("Repeat delay (milliseconds)"); textFormat: Text.PlainText; font.pixelSize: 13; color: theme.foreground }
                                WfSpinBox {
                                    from: 100
                                    to: 2000
                                    stepSize: 50
                                    value: keyboardManager.settings.repeat_delay || 250
                                    onValueModified: keyboardManager.set("repeat_delay", value)
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Caps Lock presets replace Caps Lock options, including Omarchy's Shift+Caps Compose behavior. Other XKB options are preserved.")
                                textFormat: Text.PlainText
                                font.pixelSize: 12
                                color: theme.foreground
                                opacity: 0.6
                                wrapMode: Text.Wrap
                            }
                        }
                    }

                    WfCard {
                        Layout.fillWidth: true
                        implicitHeight: testBox.implicitHeight + 24
                        color: theme.background

                        ColumnLayout {
                            id: testBox
                            anchors.fill: parent
                            anchors.margins: 12
                            spacing: 6

                            WfTextField {
                                objectName: "keyboardTestField"
                                Layout.fillWidth: true
                                placeholderText: qsTr("Type here to test the keyboard")
                            }
                        }
                    }
                }
            }
        }

        WfStatusBar {
            statusText: keyboardManager.busy ? qsTr("Working…") : (keyboardManager.trial ? qsTr("Test 30 s") : qsTr("Ready"))
            statusTone: keyboardManager.trial ? "warning" : "active"
            message: keyboardManager.message

            WfButton {
                visible: !keyboardManager.trial
                iconName: "undo"
                compact: true
                text: qsTr("Review restore")
                enabled: !keyboardManager.busy && keyboardManager.canRestore
                onClicked: keyboardManager.previewRestore()
            }

            WfButton {
                visible: !keyboardManager.trial
                iconName: "play"
                compact: true
                primary: true
                text: qsTr("Review keyboard test")
                shortcutHint: "Ctrl+Enter"
                enabled: !keyboardManager.busy
                onClicked: keyboardManager.preview()
            }

            WfButton {
                visible: keyboardManager.trial
                iconName: "undo"
                compact: true
                danger: true
                text: qsTr("Revert")
                enabled: !keyboardManager.busy
                onClicked: keyboardManager.revert()
            }

            WfButton {
                visible: keyboardManager.trial
                iconName: "check"
                compact: true
                primary: true
                text: qsTr("Keep")
                enabled: !keyboardManager.busy
                onClicked: keyboardManager.keep()
            }
        }
    }

    Connections { target: keyboardManager; function onReviewReady() { confirmation.open() } }

    WfDialog {
        id: confirmation
        objectName: "keyboardConfirmation"
        title: qsTr("Review keyboard changes")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            text: keyboardManager.review
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rtl
        }
        onAccepted: keyboardManager.test()
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rtl
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    WfDialog {
        id: discard
        title: qsTr("Discard keyboard draft changes?")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            text: qsTr("Saved profiles and the current desktop keyboard settings are unchanged.")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rtl
        }
        onAccepted: {
            if (win.pendingAction === "load")
                keyboardManager.load(win.pendingFile)
            else if (win.pendingAction === "refresh")
                keyboardManager.refresh()
            else {
                win.allowClose = true
                win.close()
            }
        }
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rtl
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rtl
        heading: qsTr("Wren shortcuts")
        summary: qsTr("Edit desktop XKB layouts, Caps Lock presets, and repeat settings. Review validates with xkbcli and runs a 30-second live test before Keep writes a reversible block to ~/.config/hypr/input.lua.")
        shortcuts: [
            { keys: "Ctrl+Enter", action: qsTr("Review keyboard test") },
            { keys: "Ctrl+R", action: qsTr("Read current settings") },
            { keys: "F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Ctrl+W", action: qsTr("Close") }
        ]
    }

    Shortcut { sequence: "Ctrl+Return"; enabled: !keyboardManager.busy && !keyboardManager.trial; onActivated: keyboardManager.preview() }
    Shortcut { sequence: "Ctrl+R"; enabled: !keyboardManager.busy && !keyboardManager.trial; onActivated: win.readCurrent() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Component.onCompleted: keyboardManager.refresh()
}
