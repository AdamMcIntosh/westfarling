import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1100
    height: 780
    minimumWidth: 800
    minimumHeight: 580
    visible: true
    title: qsTr("Jerboa — Mouse Utilities")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property var bounds: mouseUtilities.desktopBounds

    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    Component.onCompleted: mouseUtilities.refresh()

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        WfTopBar {
            iconName: "crosshair"
            title: qsTr("Jerboa")

            WfButton {
                objectName: "locatePointerButton"
                iconName: "crosshair"
                text: qsTr("Locate pointer")
                shortcutHint: "Ctrl+L"
                primary: true
                enabled: mouseUtilities.hyprlandReady && !mouseUtilities.busy
                onClicked: mouseUtilities.locatePointer()
            }

            WfButton {
                objectName: "resetZoomButton"
                iconName: "fit"
                text: qsTr("Reset zoom")
                shortcutHint: "Ctrl+0"
                enabled: mouseUtilities.hyprlandReady && !mouseUtilities.busy
                onClicked: mouseUtilities.resetZoom()
            }

            Item { Layout.fillWidth: true }

            WfButton {
                objectName: "refreshMouseButton"
                iconName: "refresh"
                subtle: true
                compact: true
                tooltipText: qsTr("Refresh")
                shortcutHint: "Ctrl+R"
                enabled: !mouseUtilities.busy && !mouseUtilities.trial
                onClicked: mouseUtilities.refresh()
            }

            WfButton {
                objectName: "mouseHelpButton"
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

            RowLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 14

                // Left pane: Mouse Jump multi-monitor artboard & edge wrap.
                WfCard {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: theme.background

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 10

                        Label {
                            text: qsTr("Mouse Jump & Edge Wrap")
                            textFormat: Text.PlainText
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                            color: theme.foreground
                        }

                        Label {
                            Layout.fillWidth: true
                            text: qsTr("Click anywhere on the monitor map to move the pointer, or jump to a monitor center or opposite desktop edge.")
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            color: theme.foreground
                            opacity: 0.65
                            wrapMode: Text.Wrap
                        }

                        WfCard {
                            id: mapFrame
                            objectName: "monitorMapFrame"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            recessed: true
                            clip: true

                            Item {
                                id: mapCanvas
                                objectName: "monitorMapCanvas"
                                anchors.fill: parent
                                anchors.margins: 14
                                LayoutMirroring.enabled: false
                                LayoutMirroring.childrenInherit: true

                                readonly property real scaleFactor: Math.min(width / Math.max(1, win.bounds.width),
                                                                             height / Math.max(1, win.bounds.height))
                                readonly property real offsetX: (width - win.bounds.width * scaleFactor) / 2
                                readonly property real offsetY: (height - win.bounds.height * scaleFactor) / 2

                                Repeater {
                                    model: mouseUtilities.monitors
                                    Rectangle {
                                        id: monBox
                                        required property var modelData
                                        readonly property bool activeMon: monBox.modelData.name === mouseUtilities.cursorMonitor
                                        x: mapCanvas.offsetX + (monBox.modelData.x - win.bounds.x) * mapCanvas.scaleFactor
                                        y: mapCanvas.offsetY + (monBox.modelData.y - win.bounds.y) * mapCanvas.scaleFactor
                                        width: Math.max(24, monBox.modelData.width * mapCanvas.scaleFactor)
                                        height: Math.max(18, monBox.modelData.height * mapCanvas.scaleFactor)
                                        radius: Math.min(4, theme.radius)
                                        color: monBox.activeMon
                                            ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.2)
                                            : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.07)
                                        border.width: monBox.activeMon ? 2 : 1
                                        border.color: monBox.activeMon
                                            ? theme.accent
                                            : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.28)

                                        Column {
                                            anchors.centerIn: parent
                                            spacing: 2

                                            Label {
                                                anchors.horizontalCenter: parent.horizontalCenter
                                                textFormat: Text.PlainText
                                                font.weight: Font.DemiBold
                                                font.pixelSize: 13
                                                color: theme.foreground
                                                text: monBox.modelData.name
                                            }

                                            Label {
                                                anchors.horizontalCenter: parent.horizontalCenter
                                                textFormat: Text.PlainText
                                                font.pixelSize: 11
                                                color: theme.foreground
                                                opacity: 0.65
                                                text: monBox.modelData.width + " × " + monBox.modelData.height
                                            }
                                        }
                                    }
                                }

                                Rectangle {
                                    id: pointerDot
                                    objectName: "pointerDot"
                                    visible: mouseUtilities.hyprlandReady && mouseUtilities.monitors.length > 0
                                    width: 14
                                    height: 14
                                    radius: 7
                                    color: "#ef4444"
                                    border.width: 2
                                    border.color: "#ffffff"
                                    x: mapCanvas.offsetX + (mouseUtilities.cursorX - win.bounds.x) * mapCanvas.scaleFactor - 7
                                    y: mapCanvas.offsetY + (mouseUtilities.cursorY - win.bounds.y) * mapCanvas.scaleFactor - 7
                                }

                                MouseArea {
                                    objectName: "mapJumpArea"
                                    anchors.fill: parent
                                    enabled: mouseUtilities.hyprlandReady && !mouseUtilities.busy && mouseUtilities.monitors.length > 0
                                    cursorShape: Qt.CrossCursor
                                    onClicked: function(mouse) {
                                        const lx = win.bounds.x + (mouse.x - mapCanvas.offsetX) / Math.max(0.0001, mapCanvas.scaleFactor)
                                        const ly = win.bounds.y + (mouse.y - mapCanvas.offsetY) / Math.max(0.0001, mapCanvas.scaleFactor)
                                        mouseUtilities.jumpTo(lx, ly)
                                    }
                                }
                            }

                            Label {
                                anchors.centerIn: parent
                                width: parent.width - 32
                                horizontalAlignment: Text.AlignHCenter
                                textFormat: Text.PlainText
                                font.pixelSize: 13
                                color: theme.foreground
                                opacity: 0.58
                                wrapMode: Text.Wrap
                                visible: !mouseUtilities.hyprlandReady || mouseUtilities.monitors.length === 0
                                text: qsTr("Start Jerboa inside an active Hyprland session to view monitors and jump the pointer.")
                            }
                        }

                        Flow {
                            Layout.fillWidth: true
                            spacing: 6

                            Repeater {
                                model: mouseUtilities.monitors
                                WfButton {
                                    id: monBtn
                                    required property var modelData
                                    required property int index
                                    objectName: "jumpMonitor_" + monBtn.index
                                    iconName: "monitor"
                                    compact: true
                                    text: (monBtn.index + 1) + ": " + monBtn.modelData.name
                                    enabled: mouseUtilities.hyprlandReady && !mouseUtilities.busy
                                    onClicked: mouseUtilities.jumpToMonitor(monBtn.modelData.name)
                                }
                            }

                            WfButton {
                                objectName: "wrapLeftButton"
                                compact: true
                                text: qsTr("Wrap left → right")
                                enabled: mouseUtilities.hyprlandReady && !mouseUtilities.busy
                                onClicked: mouseUtilities.wrapEdge("left")
                            }

                            WfButton {
                                objectName: "wrapRightButton"
                                compact: true
                                text: qsTr("Wrap right → left")
                                enabled: mouseUtilities.hyprlandReady && !mouseUtilities.busy
                                onClicked: mouseUtilities.wrapEdge("right")
                            }
                        }
                    }
                }

                // Right pane: fixed width 456 px so the monitor map retains spacious click bounds.
                Item {
                    Layout.preferredWidth: 456
                    Layout.minimumWidth: 416
                    Layout.maximumWidth: 456
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 14

                        WfCard {
                            Layout.fillWidth: true
                            implicitHeight: policyCol.implicitHeight + 28
                            color: theme.background
                            accented: mouseUtilities.trial

                            ColumnLayout {
                                id: policyCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8

                                Label {
                                    text: qsTr("Auto Hide Cursor & Warp Policy")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    Label {
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: 1
                                        text: qsTr("Auto-hide idle timeout (seconds, 0 = off)")
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        color: theme.foreground
                                        wrapMode: Text.Wrap
                                    }
                                    WfSpinBox {
                                        id: timeoutSpin
                                        objectName: "inactiveTimeoutSpin"
                                        from: 0
                                        to: 60
                                        enabled: mouseUtilities.hyprlandReady && !mouseUtilities.trial && !mouseUtilities.busy
                                        value: mouseUtilities.settings.inactive_timeout !== undefined ? mouseUtilities.settings.inactive_timeout : 0
                                        onValueModified: mouseUtilities.setSetting("inactive_timeout", value)
                                    }
                                }

                                CheckBox {
                                    id: hideKeyBox
                                    objectName: "hideOnKeyCheck"
                                    Layout.fillWidth: true
                                    text: qsTr("Hide pointer while typing (restores on motion)")
                                    enabled: mouseUtilities.hyprlandReady && !mouseUtilities.trial && !mouseUtilities.busy
                                    checked: Boolean(mouseUtilities.settings.hide_on_key_press)
                                    contentItem: Label {
                                        text: hideKeyBox.text
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        wrapMode: Text.Wrap
                                        color: theme.foreground
                                        opacity: hideKeyBox.enabled ? 0.9 : 0.45
                                        leftPadding: win.rtl ? 0 : hideKeyBox.indicator.width + hideKeyBox.spacing
                                        rightPadding: win.rtl ? hideKeyBox.indicator.width + hideKeyBox.spacing : 0
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                    onToggled: mouseUtilities.setSetting("hide_on_key_press", checked)
                                }

                                CheckBox {
                                    id: noWarpsBox
                                    objectName: "noWarpsCheck"
                                    Layout.fillWidth: true
                                    text: qsTr("Disable automatic focus pointer warps (cursor:no_warps)")
                                    enabled: mouseUtilities.hyprlandReady && !mouseUtilities.trial && !mouseUtilities.busy
                                    checked: Boolean(mouseUtilities.settings.no_warps)
                                    contentItem: Label {
                                        text: noWarpsBox.text
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        wrapMode: Text.Wrap
                                        color: theme.foreground
                                        opacity: noWarpsBox.enabled ? 0.9 : 0.45
                                        leftPadding: win.rtl ? 0 : noWarpsBox.indicator.width + noWarpsBox.spacing
                                        rightPadding: win.rtl ? noWarpsBox.indicator.width + noWarpsBox.spacing : 0
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                    onToggled: mouseUtilities.setSetting("no_warps", checked)
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    Label {
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: 1
                                        text: qsTr("Workspace switch warp")
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        color: theme.foreground
                                        wrapMode: Text.Wrap
                                    }
                                    WfComboBox {
                                        id: wsWarpCombo
                                        objectName: "workspaceWarpCombo"
                                        Layout.preferredWidth: 146
                                        enabled: mouseUtilities.hyprlandReady && !mouseUtilities.trial && !mouseUtilities.busy
                                        model: [qsTr("Off"), qsTr("Enabled"), qsTr("Force")]
                                        currentIndex: mouseUtilities.settings.warp_on_change_workspace !== undefined ? mouseUtilities.settings.warp_on_change_workspace : 1
                                        onActivated: mouseUtilities.setSetting("warp_on_change_workspace", currentIndex)
                                    }
                                }

                                Flow {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    WfButton {
                                        objectName: "testCursorButton"
                                        iconName: "play"
                                        compact: true
                                        primary: mouseUtilities.dirty && !mouseUtilities.trial
                                        text: qsTr("Test 30 s")
                                        enabled: mouseUtilities.hyprlandReady && mouseUtilities.dirty && !mouseUtilities.trial && !mouseUtilities.busy
                                        onClicked: mouseUtilities.startTrial()
                                    }
                                    WfButton {
                                        objectName: "keepCursorButton"
                                        iconName: "check"
                                        compact: true
                                        primary: mouseUtilities.trial
                                        text: qsTr("Keep")
                                        enabled: mouseUtilities.trial && !mouseUtilities.busy
                                        onClicked: mouseUtilities.keepSettings()
                                    }
                                    WfButton {
                                        objectName: "revertCursorButton"
                                        iconName: "undo"
                                        compact: true
                                        danger: true
                                        text: qsTr("Revert")
                                        enabled: mouseUtilities.trial && !mouseUtilities.busy
                                        onClicked: mouseUtilities.revertTrial()
                                    }
                                    WfButton {
                                        objectName: "restoreCursorButton"
                                        iconName: "undo"
                                        compact: true
                                        subtle: true
                                        text: qsTr("Restore previous")
                                        enabled: mouseUtilities.canRestore && !mouseUtilities.trial && !mouseUtilities.busy
                                        onClicked: mouseUtilities.restorePrevious()
                                    }
                                }
                            }
                        }

                        WfCard {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            color: theme.background

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8

                                Label {
                                    text: qsTr("Wayland & Hyprland Capability Checklist")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                }

                                ListView {
                                    id: capList
                                    objectName: "capabilityList"
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    spacing: 6
                                    model: mouseUtilities.capabilities
                                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                                    delegate: WfCard {
                                        id: capRow
                                        required property var modelData
                                        width: capList.width
                                        height: capCol.implicitHeight + 16

                                        ColumnLayout {
                                            id: capCol
                                            anchors.fill: parent
                                            anchors.margins: 8
                                            spacing: 3

                                            RowLayout {
                                                Layout.fillWidth: true

                                                Label {
                                                    Layout.fillWidth: true
                                                    textFormat: Text.PlainText
                                                    font.weight: Font.DemiBold
                                                    font.pixelSize: 12
                                                    color: theme.foreground
                                                    text: capRow.modelData.name
                                                }

                                                Label {
                                                    textFormat: Text.PlainText
                                                    font.pixelSize: 11
                                                    font.weight: Font.DemiBold
                                                    color: capRow.modelData.status === "supported"
                                                        ? theme.accent
                                                        : (capRow.modelData.status === "partial" ? theme.foreground : (theme.colors.red || "#ef4444"))
                                                    text: capRow.modelData.statusLabel
                                                }
                                            }

                                            Label {
                                                Layout.fillWidth: true
                                                textFormat: Text.PlainText
                                                font.pixelSize: 11
                                                color: theme.foreground
                                                opacity: 0.68
                                                wrapMode: Text.Wrap
                                                text: capRow.modelData.detail
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        WfStatusBar {
            statusText: mouseUtilities.busy ? qsTr("Working…") : (mouseUtilities.trial ? qsTr("Test 30 s") : (mouseUtilities.hyprlandReady ? qsTr("Ready") : qsTr("Limited")))
            statusTone: mouseUtilities.trial ? "warning" : (mouseUtilities.hyprlandReady ? "active" : "idle")
            message: mouseUtilities.message
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rtl
        heading: qsTr("Jerboa shortcuts")
        summary: qsTr("Jump the pointer across multi-monitor layouts, pulse Hyprland cursor zoom to locate the pointer, and test auto-hide/warp cursor policies for 30 seconds before writing a reversible block to ~/.config/hypr/input.lua.")
        shortcuts: [
            { keys: "1 – 4", action: qsTr("Jump pointer to monitor") },
            { keys: "Ctrl+L", action: qsTr("Locate pointer") },
            { keys: "Ctrl+0", action: qsTr("Reset zoom") },
            { keys: "Ctrl+R", action: qsTr("Refresh") },
            { keys: "F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Escape / Ctrl+W", action: qsTr("Close") }
        ]
    }

    Shortcut { sequence: "1"; enabled: !help.opened && !timeoutSpin.activeFocus && mouseUtilities.monitors.length >= 1; onActivated: mouseUtilities.jumpToMonitor(mouseUtilities.monitors[0].name) }
    Shortcut { sequence: "2"; enabled: !help.opened && !timeoutSpin.activeFocus && mouseUtilities.monitors.length >= 2; onActivated: mouseUtilities.jumpToMonitor(mouseUtilities.monitors[1].name) }
    Shortcut { sequence: "3"; enabled: !help.opened && !timeoutSpin.activeFocus && mouseUtilities.monitors.length >= 3; onActivated: mouseUtilities.jumpToMonitor(mouseUtilities.monitors[2].name) }
    Shortcut { sequence: "4"; enabled: !help.opened && !timeoutSpin.activeFocus && mouseUtilities.monitors.length >= 4; onActivated: mouseUtilities.jumpToMonitor(mouseUtilities.monitors[3].name) }
    Shortcut { sequence: "Ctrl+L"; enabled: !help.opened && mouseUtilities.hyprlandReady; onActivated: mouseUtilities.locatePointer() }
    Shortcut { sequence: "Ctrl+0"; enabled: !help.opened && mouseUtilities.hyprlandReady; onActivated: mouseUtilities.resetZoom() }
    Shortcut { sequence: "Ctrl+R"; enabled: !help.opened && !mouseUtilities.busy && !mouseUtilities.trial; onActivated: mouseUtilities.refresh() }
    Shortcut { sequence: "Ctrl+W"; enabled: !help.opened; onActivated: win.close() }
    Shortcut { sequence: "Escape"; enabled: !help.opened; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
}
