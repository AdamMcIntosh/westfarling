import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 880
    height: 660
    minimumWidth: 700
    minimumHeight: 540
    visible: true
    title: qsTr("Moth — Theme Scheduler")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property bool allowClose: false
    property bool reloadPending: false

    function requestReload() {
        if (themeScheduler.dirty) {
            reloadPending = true
            discard.open()
        } else {
            themeScheduler.reload()
        }
    }
    function review() {
        if (themeScheduler.preview())
            confirmation.open()
    }

    onClosing: function(event) {
        if (themeScheduler.busy)
            event.accepted = false
        else if (themeScheduler.dirty && !allowClose) {
            event.accepted = false
            reloadPending = false
            discard.open()
        }
    }

    Shortcut { sequence: "Ctrl+S"; enabled: !themeScheduler.busy; onActivated: win.review() }
    Shortcut { sequence: "Ctrl+R"; enabled: !themeScheduler.busy; onActivated: win.requestReload() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.opened ? help.close() : help.open() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            WfTopBar {
                iconName: "sun"
                title: qsTr("Moth")

                Item { Layout.fillWidth: true }

                WfButton {
                    iconName: "refresh"
                    subtle: true
                    compact: true
                    tooltipText: qsTr("Reload")
                    shortcutHint: "Ctrl+R"
                    enabled: !themeScheduler.busy
                    onClicked: win.requestReload()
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
                    id: scroller
                    anchors.fill: parent
                    anchors.margins: 16
                    contentWidth: availableWidth
                    clip: true

                    ColumnLayout {
                        width: Math.min(620, scroller.availableWidth)
                        anchors.horizontalCenter: parent.horizontalCenter
                        spacing: 14
                        enabled: !themeScheduler.busy

                        WfCard {
                            Layout.fillWidth: true
                            implicitHeight: schedCol.implicitHeight + 36
                            color: theme.background
                            accented: themeScheduler.draft.enabled

                            ColumnLayout {
                                id: schedCol
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 14

                                Switch {
                                    objectName: "mothEnabled"
                                    text: qsTr("Enable automatic theme switching")
                                    checked: themeScheduler.draft.enabled
                                    onToggled: themeScheduler.setField("enabled", checked)
                                }

                                GridLayout {
                                    Layout.fillWidth: true
                                    columns: 2
                                    columnSpacing: 16
                                    rowSpacing: 8

                                    RowLayout {
                                        spacing: 6
                                        WfIcon { name: "sun"; size: 14; color: theme.accent }
                                        Label { text: qsTr("Light theme"); textFormat: Text.PlainText; font.pixelSize: 12; font.weight: Font.DemiBold; color: theme.foreground }
                                    }
                                    Label { text: qsTr("Switch time (24-hour)"); textFormat: Text.PlainText; font.pixelSize: 12; color: theme.foreground; opacity: 0.75; Layout.preferredWidth: 180 }

                                    WfComboBox {
                                        objectName: "mothLight"
                                        Layout.fillWidth: true
                                        model: themeScheduler.themes
                                        currentIndex: model.indexOf(themeScheduler.draft.lightTheme)
                                        onActivated: themeScheduler.setField("lightTheme", currentText)
                                    }
                                    WfTextField {
                                        objectName: "mothLightAt"
                                        Layout.preferredWidth: 180
                                        text: themeScheduler.draft.lightAt
                                        placeholderText: "07:00"
                                        onTextEdited: themeScheduler.setField("lightAt", text)
                                    }

                                    RowLayout {
                                        spacing: 6
                                        Layout.topMargin: 6
                                        WfIcon { name: "moon"; size: 14; color: theme.accent }
                                        Label { text: qsTr("Dark theme"); textFormat: Text.PlainText; font.pixelSize: 12; font.weight: Font.DemiBold; color: theme.foreground }
                                    }
                                    Label { text: qsTr("Switch time (24-hour)"); textFormat: Text.PlainText; font.pixelSize: 12; color: theme.foreground; opacity: 0.75; Layout.preferredWidth: 180; Layout.topMargin: 6 }

                                    WfComboBox {
                                        objectName: "mothDark"
                                        Layout.fillWidth: true
                                        model: themeScheduler.themes
                                        currentIndex: model.indexOf(themeScheduler.draft.darkTheme)
                                        onActivated: themeScheduler.setField("darkTheme", currentText)
                                    }
                                    WfTextField {
                                        objectName: "mothDarkAt"
                                        Layout.preferredWidth: 180
                                        text: themeScheduler.draft.darkAt
                                        placeholderText: "19:00"
                                        onTextEdited: themeScheduler.setField("darkAt", text)
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Times follow the local timezone. Missed calendar switches are checked after login or resume; the computer is not woken for a theme change.")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    color: theme.foreground
                                    opacity: 0.62
                                    wrapMode: Text.Wrap
                                }
                            }
                        }

                        WfCard {
                            Layout.fillWidth: true
                            implicitHeight: pauseCol.implicitHeight + 28
                            color: theme.background

                            ColumnLayout {
                                id: pauseCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 10

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    Label {
                                        Layout.fillWidth: true
                                        text: themeScheduler.draft.pauseUntil > 0
                                            ? qsTr("Pause ends: %1").arg(new Date(themeScheduler.draft.pauseUntil * 1000).toLocaleString(Qt.locale()))
                                            : qsTr("Not paused")
                                        textFormat: Text.PlainText
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                        color: theme.foreground
                                    }

                                    WfButton {
                                        iconName: "freeze"
                                        compact: true
                                        text: qsTr("Pause for one hour")
                                        enabled: themeScheduler.draft.enabled
                                        onClicked: {
                                            themeScheduler.pauseHour()
                                            win.review()
                                        }
                                    }

                                    WfButton {
                                        iconName: "play"
                                        compact: true
                                        text: qsTr("Resume schedule")
                                        enabled: themeScheduler.draft.enabled
                                        onClicked: {
                                            themeScheduler.resume()
                                            win.review()
                                        }
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: themeScheduler.status
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    color: theme.foreground
                                    opacity: 0.68
                                    wrapMode: Text.Wrap
                                }
                            }
                        }
                    }
                }
            }

            WfStatusBar {
                statusText: themeScheduler.busy ? qsTr("Working…") : (themeScheduler.dirty ? qsTr("Unsaved changes") : qsTr("No unsaved changes"))
                statusTone: themeScheduler.dirty ? "warning" : (themeScheduler.draft.enabled ? "active" : "idle")
                message: themeScheduler.message

                WfButton {
                    iconName: "check"
                    compact: true
                    primary: true
                    text: qsTr("Review schedule")
                    shortcutHint: "Ctrl+S"
                    enabled: !themeScheduler.busy
                    onClicked: win.review()
                }
            }
        }
    }

    WfDialog {
        id: confirmation
        objectName: "mothConfirmation"
        title: qsTr("Review schedule")
        standardButtons: Dialog.Save | Dialog.Cancel
        onAccepted: themeScheduler.apply()
        contentItem: Label {
            text: themeScheduler.review
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rightToLeft
        }
    }

    WfDialog {
        id: discard
        title: qsTr("Discard unsaved changes?")
        standardButtons: Dialog.Discard | Dialog.Cancel
        onDiscarded: {
            if (win.reloadPending)
                themeScheduler.reload()
            else {
                win.allowClose = true
                win.close()
            }
        }
        contentItem: Label {
            text: qsTr("Your draft has not been saved.")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rightToLeft
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rightToLeft
        heading: qsTr("Moth shortcuts")
        summary: qsTr("Schedule two daily Omarchy theme switches via a per-user systemd timer. Manual theme changes last until the next scheduled event; pause holds your choice for one hour.")
        shortcuts: [
            { keys: "Ctrl+S", action: qsTr("Review schedule") },
            { keys: "Ctrl+R", action: qsTr("Reload") },
            { keys: "F1 / Ctrl+?", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Ctrl+W / Ctrl+Q", action: qsTr("Close") }
        ]
    }
}
