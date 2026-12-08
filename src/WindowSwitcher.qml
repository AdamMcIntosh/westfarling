import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 840
    height: 620
    minimumWidth: 640
    minimumHeight: 440
    visible: true
    title: qsTr("Swift — Window Switcher")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.foreground: theme.foreground
    Material.background: theme.background

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    onClosing: function(event) {
        if (windowSwitcher.busy) {
            windowSwitcher.cancel()
            event.accepted = false
        }
    }

    function step(delta) {
        if (windows.count)
            windows.currentIndex = (windows.currentIndex + delta + windows.count) % windows.count
    }
    function activate() {
        if (windows.currentIndex >= 0 && !windowSwitcher.busy)
            windowSwitcher.focus(windowSwitcher.windows[windows.currentIndex].address)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        WfTopBar {
            iconName: "window"
            title: qsTr("Swift")

            WfComboBox {
                id: apps
                objectName: "switcherApps"
                Layout.fillWidth: true
                Layout.minimumWidth: 160
                model: windowSwitcher.applications
                currentIndex: windowSwitcher.applications.indexOf(windowSwitcher.application)
                enabled: !windowSwitcher.busy
                onActivated: windowSwitcher.setApplication(currentText)
            }

            WfComboBox {
                Layout.preferredWidth: 210
                model: [qsTr("All workspaces"), qsTr("Starting workspace"), qsTr("Starting monitor")]
                enabled: !windowSwitcher.busy
                onActivated: windowSwitcher.setScope(currentIndex)
            }

            WfButton {
                iconName: "refresh"
                subtle: true
                compact: true
                tooltipText: qsTr("Refresh")
                shortcutHint: "Ctrl+R"
                enabled: !windowSwitcher.busy
                onClicked: windowSwitcher.refresh()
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

            ListView {
                id: windows
                objectName: "switcherWindows"
                anchors.fill: parent
                anchors.margins: 14
                clip: true
                spacing: 6
                model: windowSwitcher.windows
                currentIndex: count ? 0 : -1
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                delegate: WfCard {
                    id: winCard
                    required property var modelData
                    required property int index
                    readonly property bool selected: windows.currentIndex === winCard.index
                    width: windows.width
                    height: 62
                    accented: winCard.selected

                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: !windowSwitcher.busy
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            windows.currentIndex = winCard.index
                            win.activate()
                        }
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 14
                        anchors.rightMargin: 14
                        spacing: 12

                        Rectangle {
                            Layout.preferredWidth: 34
                            Layout.preferredHeight: 34
                            radius: Math.min(4, theme.radius)
                            color: winCard.selected
                                ? theme.accent
                                : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.07)

                            WfIcon {
                                anchors.centerIn: parent
                                name: "window"
                                size: 16
                                color: winCard.selected ? theme.accentForeground : theme.foreground
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Label {
                                Layout.fillWidth: true
                                text: winCard.modelData.title || winCard.modelData.initialClass
                                textFormat: Text.PlainText
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                color: theme.foreground
                                maximumLineCount: 1
                                elide: Text.ElideRight
                            }

                            Label {
                                Layout.fillWidth: true
                                text: qsTr("Workspace %1 · Monitor %2 · %3")
                                    .arg(winCard.modelData.workspace.name)
                                    .arg(winCard.modelData.monitor)
                                    .arg(winCard.modelData.address)
                                textFormat: Text.PlainText
                                font.pixelSize: 12
                                color: theme.foreground
                                opacity: 0.62
                                maximumLineCount: 1
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                width: parent.width - 48
                horizontalAlignment: Text.AlignHCenter
                textFormat: Text.PlainText
                font.pixelSize: 13
                color: theme.foreground
                opacity: 0.58
                wrapMode: Text.Wrap
                visible: windows.count === 0 && !windowSwitcher.busy
                text: qsTr("No matching windows. Try another application or scope.")
            }
        }

        WfStatusBar {
            statusText: windowSwitcher.busy ? qsTr("Working…") : (windows.count > 0 ? qsTr("Ready") : qsTr("Idle"))
            statusTone: windows.count > 0 ? "active" : "idle"
            message: windowSwitcher.message

            WfButton {
                visible: windowSwitcher.busy
                iconName: "stop"
                compact: true
                danger: true
                text: qsTr("Cancel operation")
                onClicked: windowSwitcher.cancel()
            }

            WfToolGroup {
                WfButton {
                    compact: true
                    subtle: true
                    text: qsTr("Previous")
                    shortcutHint: "Ctrl+P"
                    enabled: !windowSwitcher.busy && windows.count > 1
                    onClicked: win.step(-1)
                }
                WfButton {
                    compact: true
                    subtle: true
                    text: qsTr("Next")
                    shortcutHint: "Ctrl+N"
                    enabled: !windowSwitcher.busy && windows.count > 1
                    onClicked: win.step(1)
                }
            }

            WfButton {
                iconName: "play"
                compact: true
                primary: true
                text: qsTr("Focus window")
                shortcutHint: "Enter"
                enabled: !windowSwitcher.busy && windows.currentIndex >= 0
                onClicked: win.activate()
            }
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rtl
        heading: qsTr("Swift shortcuts")
        summary: qsTr("Switch between open windows of the same application class without moving windows out of their existing workspaces.")
        shortcuts: [
            { keys: "Ctrl+N / Ctrl+P", action: qsTr("Next or previous window") },
            { keys: "Enter", action: qsTr("Focus window") },
            { keys: "Ctrl+R", action: qsTr("Refresh") },
            { keys: "F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Escape / Ctrl+W", action: qsTr("Close") }
        ]
    }

    Connections { target: windowSwitcher; function onFocused() { win.close() } }
    Shortcut { sequence: "Ctrl+N"; onActivated: win.step(1) }
    Shortcut { sequence: "Ctrl+P"; onActivated: win.step(-1) }
    Shortcut { sequence: "Return"; enabled: !help.opened; onActivated: win.activate() }
    Shortcut { sequence: "Ctrl+R"; onActivated: windowSwitcher.refresh() }
    Shortcut { sequence: "Escape"; enabled: !help.opened; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Component.onCompleted: windowSwitcher.refresh()
}
