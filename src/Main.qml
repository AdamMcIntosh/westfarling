import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 920
    height: 740
    minimumWidth: 760
    minimumHeight: 720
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
    Shortcut { sequence: "Q"; onActivated: Qt.quit() }
    function endTime() {
        const language = translator.language
        return backend.endsAt.toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
    }
    function toggleAwake() {
        if (backend.active || backend.busy) backend.stop()
        else backend.start([1800, 3600, 7200, 0][duration.currentIndex])
    }
    Shortcut { sequence: "Space"; enabled: !help.opened && !duration.popup.visible; onActivated: win.toggleAwake() }

    // Right-to-left languages mirror the window; the Translator sets the
    // application's layout direction.
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        RowLayout {
            anchors.fill: parent
            anchors.margins: 32
            spacing: 32
            ColumnLayout {
                Layout.preferredWidth: 180
                Layout.fillHeight: true
                Label { text: "Westfarthing"; font.pixelSize: 22; font.bold: true }
                Label { text: qsTr("Small tools. More control."); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.65 }
                Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.colors.selection }
                Label { text: qsTr("Owl"); color: theme.accent; font.pixelSize: 18; padding: 12 }
                Button { id: renameButton; text: qsTr("Otter — Bulk Rename"); Layout.fillWidth: true; Material.roundedScale: theme.radius; onClicked: renameAction.trigger(); contentItem: Label { text: renameButton.text; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter } }
                Button { id: inspectorButton; text: qsTr("Falcon — File Inspector"); Layout.fillWidth: true; Material.roundedScale: theme.radius; onClicked: inspectorAction.trigger(); contentItem: Label { text: inspectorButton.text; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter } }
                Button { id: clipboardButton; text: qsTr("Raccoon — Clipboard Tools"); Layout.fillWidth: true; Material.roundedScale: theme.radius; onClicked: clipboardAction.trigger(); contentItem: Label { text: clipboardButton.text; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter } }
                Button { id: colorsButton; text: qsTr("Chameleon — Color Picker"); Layout.fillWidth: true; Material.roundedScale: theme.radius; onClicked: colorsAction.trigger(); contentItem: Label { text: colorsButton.text; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter } }
                Button { id: templatesButton; text: qsTr("Beaver — File Templates"); Layout.fillWidth: true; Material.roundedScale: theme.radius; onClicked: templatesAction.trigger(); contentItem: Label { text: templatesButton.text; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter } }
                Button { id: resizeButton; text: qsTr("Pufferfish — Image Resizer"); Layout.fillWidth: true; Material.roundedScale: theme.radius; onClicked: resizeAction.trigger(); contentItem: Label { text: resizeButton.text; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter } }
                Button { id: previewButton; text: qsTr("Lynx — Quick Preview"); Layout.fillWidth: true; Material.roundedScale: theme.radius; onClicked: previewAction.trigger(); contentItem: Label { text: previewButton.text; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter } }
                Item { Layout.fillHeight: true }
                Label { text: qsTr("Keyboard shortcuts: ?"); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.65 }
            }
            Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; color: theme.colors.selection }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 18
                Label { text: qsTr("Owl"); font.pixelSize: 36; font.bold: true }
                Label {
                    text: qsTr("Keep watch while you work.")
                    font.pixelSize: 18; opacity: 0.7
                    Layout.fillWidth: true; wrapMode: Text.Wrap
                }
                Rectangle {
                    Layout.fillWidth: true; Layout.preferredHeight: 100
                    radius: theme.radius; color: theme.colors.selection
                    ColumnLayout {
                        anchors.fill: parent; anchors.margins: 16
                        Label {
                            objectName: "status"
                            text: backend.busy ? qsTr("Starting…") : backend.active ? qsTr("Keeping watch") : qsTr("Owl is off")
                            font.pixelSize: 22; color: backend.active ? theme.accent : theme.foreground
                        }
                        Label {
                            Layout.fillWidth: true; wrapMode: Text.Wrap
                            text: backend.active ? (isNaN(backend.endsAt.getTime()) ? qsTr("Until you stop or close Westfarthing") : qsTr("Ends at %1").arg(win.endTime())) : qsTr("Your existing desktop idle settings apply.")
                            opacity: 0.7
                        }
                    }
                }
                Label { text: qsTr("Session duration"); font.bold: true }
                ComboBox {
                    id: duration
                    objectName: "duration"
                    Layout.fillWidth: true
                    enabled: !backend.active && !backend.busy
                    Material.roundedScale: theme.radius
                    model: [qsTr("30 minutes"), qsTr("1 hour"), qsTr("2 hours"), qsTr("Indefinitely")]
                }
                Label {
                    Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.7
                    text: qsTr("Pauses automatic locking and the screensaver. Manual lock and suspend still work. Keep this window open for the session.")
                }
                Label {
                    objectName: "error"
                    visible: text.length > 0
                    text: backend.error
                    color: theme.colors.red
                    Layout.fillWidth: true; wrapMode: Text.Wrap
                }
                Button {
                    id: awakeButton
                    objectName: "awakeButton"
                    text: backend.active || backend.busy ? qsTr("Stop Owl") : qsTr("Start Owl")
                    highlighted: true
                    background: Rectangle { color: awakeButton.down ? Qt.darker(theme.accent, 1.15) : theme.accent; radius: theme.radius }
                    Material.roundedScale: theme.radius
                    focusPolicy: Qt.NoFocus
                    onClicked: win.toggleAwake()
                    contentItem: Label {
                        text: awakeButton.text; font: awakeButton.font
                        color: theme.accentForeground
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }
                Item { Layout.fillHeight: true }
                Label { text: qsTr("Space to start or stop"); opacity: 0.5 }
            }
        }
    }

    Popup {
        id: help
        objectName: "help"
        anchors.centerIn: Overlay.overlay
        modal: true
        focus: true
        padding: 24
        background: Rectangle {
            color: theme.background
            border.color: theme.colors.selection
            radius: theme.radius
        }

        ColumnLayout {
            spacing: 8
            // A popup is not an Item and doesn't inherit the window's
            // mirroring, so its content opts in.
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true

            Repeater {
                model: [
                    { keys: "Space", action: qsTr("Start or stop Owl") },
                    { keys: "?", action: qsTr("Show or hide the shortcuts") },
                    { keys: "Q", action: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    spacing: 24

                    Label {
                        Layout.preferredWidth: 64
                        text: modelData.keys
                        color: theme.accent
                        font.bold: true
                    }
                    Label { text: modelData.action }
                }
            }
        }
    }
}
