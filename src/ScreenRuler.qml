import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1040
    height: 740
    minimumWidth: 720
    minimumHeight: 540
    visible: true
    title: qsTr("Mantis — Screen Ruler")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool compactBar: win.width < 840
    property real zoom: 0
    readonly property var zoomValues: [0, 1, 2, 4]
    readonly property var zoomLabels: [qsTr("Fit"), "100%", "200%", "400%"]
    readonly property int zoomIndex: Math.max(0, win.zoomValues.indexOf(win.zoom))
    readonly property var selection: screenRuler.measurement
    readonly property bool hasSelection: selection.width !== undefined
    readonly property bool busy: screenRuler.busy || screenCapture.busy

    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    function setZoomIndex(idx) {
        const bounded = Math.max(0, Math.min(win.zoomValues.length - 1, idx))
        win.zoom = win.zoomValues[bounded]
        viewport.contentX = 0
        viewport.contentY = 0
    }

    onClosing: function(event) {
        if (busy) {
            event.accepted = false
            screenCapture.cancel()
            screenRuler.cancel()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        WfTopBar {
            iconName: "ruler"
            title: win.compactBar ? "" : qsTr("Mantis")

            Row {
                spacing: 6

                WfButton {
                    iconName: "capture"
                    text: qsTr("Capture screen")
                    primary: screenRuler.imageWidth === 0
                    enabled: !win.busy
                    onClicked: screenCapture.capture()
                }

                WfButton {
                    iconName: "image"
                    text: win.compactBar ? "" : qsTr("Open image")
                    tooltipText: qsTr("Open image")
                    shortcutHint: "Ctrl+O"
                    enabled: !win.busy
                    onClicked: rulerPicker.openFile()
                }

                WfButton {
                    visible: screenRuler.imageWidth > 0
                    iconName: "close"
                    danger: true
                    tooltipText: qsTr("Clear image")
                    enabled: !win.busy
                    onClicked: screenRuler.clearImage()
                }

                WfButton {
                    visible: win.busy
                    iconName: "stop"
                    danger: true
                    text: qsTr("Cancel")
                    onClicked: {
                        screenCapture.cancel()
                        screenRuler.cancel()
                    }
                }
            }

            Item { Layout.fillWidth: true }

            WfToolGroup {
                WfButton {
                    iconName: "copy"
                    subtle: true
                    compact: true
                    text: win.compactBar ? "" : qsTr("Copy measurement")
                    tooltipText: qsTr("Copy measurement")
                    shortcutHint: "Ctrl+C"
                    enabled: win.hasSelection && !win.busy
                    onClicked: screenRuler.copyMeasurement()
                }

                WfButton {
                    iconName: "clear"
                    subtle: true
                    compact: true
                    danger: true
                    tooltipText: qsTr("Clear measurement")
                    enabled: win.hasSelection && !win.busy
                    onClicked: screenRuler.clearSelection()
                }
            }

            WfButton {
                iconName: "help"
                subtle: true
                tooltipText: qsTr("Keyboard shortcuts")
                shortcutHint: "?"
                onClicked: help.opened ? help.close() : help.open()
            }
        }

        WfStageBackdrop {
            Layout.fillWidth: true
            Layout.fillHeight: true

            Flickable {
                id: viewport
                objectName: "rulerViewport"
                anchors.fill: parent
                clip: true
                visible: screenRuler.imageWidth > 0

                // Keep image geometry in physical left-to-right coordinates in every locale.
                LayoutMirroring.enabled: false
                LayoutMirroring.childrenInherit: true

                readonly property real pad: 20
                readonly property real factor: win.zoom > 0
                    ? win.zoom
                    : Math.min(Math.max(1, width - pad * 2) / Math.max(1, screenRuler.imageWidth),
                               Math.max(1, height - pad * 2) / Math.max(1, screenRuler.imageHeight),
                               1)
                contentWidth: Math.max(width, picture.width + pad * 2)
                contentHeight: Math.max(height, picture.height + pad * 2)
                interactive: false
                ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                Image {
                    id: picture
                    objectName: "rulerImage"
                    x: Math.max(viewport.pad, (viewport.width - width) / 2)
                    y: Math.max(viewport.pad, (viewport.height - height) / 2)
                    width: screenRuler.imageWidth * viewport.factor
                    height: screenRuler.imageHeight * viewport.factor
                    source: screenRuler.imageSource
                    cache: false
                    smooth: false

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: -1
                        color: "transparent"
                        border.width: 1
                        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.18)
                    }

                    Rectangle {
                        visible: win.hasSelection
                        x: (win.selection.x || 0) * viewport.factor
                        y: (win.selection.y || 0) * viewport.factor
                        width: (win.selection.width || 0) * viewport.factor
                        height: (win.selection.height || 0) * viewport.factor
                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                        border.color: theme.accent
                        border.width: 1.5
                    }

                    Rectangle {
                        visible: win.hasSelection
                        color: theme.colors.red || "#ef4444"
                        height: 2
                        x: (win.selection.x1 || 0) * viewport.factor
                        y: (win.selection.y1 || 0) * viewport.factor
                        width: (win.selection.distance || 0) * viewport.factor
                        transformOrigin: Item.TopLeft
                        rotation: Math.atan2((win.selection.y2 || 0) - (win.selection.y1 || 0),
                                             (win.selection.x2 || 0) - (win.selection.x1 || 0)) * 180 / Math.PI
                    }

                    MouseArea {
                        objectName: "rulerMeasureArea"
                        anchors.fill: parent
                        enabled: !win.busy
                        cursorShape: Qt.CrossCursor
                        property real startX: 0
                        property real startY: 0
                        onPressed: function(mouse) {
                            startX = mouse.x / viewport.factor
                            startY = mouse.y / viewport.factor
                            screenRuler.select(startX, startY, startX, startY)
                        }
                        onPositionChanged: function(mouse) {
                            if (pressed)
                                screenRuler.select(startX, startY, mouse.x / viewport.factor, mouse.y / viewport.factor)
                        }
                        onReleased: function(mouse) {
                            screenRuler.select(startX, startY, mouse.x / viewport.factor, mouse.y / viewport.factor)
                        }
                    }
                }
            }

            Item {
                anchors.fill: parent
                visible: screenRuler.imageWidth === 0

                ColumnLayout {
                    anchors.centerIn: parent
                    width: Math.min(540, parent.width - 48)
                    spacing: 12

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 48
                        Layout.preferredHeight: 48
                        radius: Math.min(6, theme.radius)
                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                        border.width: 1
                        border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.32)

                        WfIcon {
                            anchors.centerIn: parent
                            name: "ruler"
                            size: 22
                            color: theme.accent
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: qsTr("Measure exact pixels")
                        textFormat: Text.PlainText
                        font.pixelSize: 21
                        font.weight: Font.DemiBold
                        color: theme.foreground
                        wrapMode: Text.Wrap
                    }

                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.maximumWidth: 460
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: qsTr("Capture a frozen screenshot or open an image, then drag across any region to inspect pixel origin, width, height, and diagonal distance.")
                        textFormat: Text.PlainText
                        font.pixelSize: 13
                        lineHeight: 1.25
                        color: theme.foreground
                        opacity: 0.68
                        wrapMode: Text.Wrap
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.topMargin: 8
                        spacing: 12

                        WfLaunchCard {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.fillHeight: true
                            emphasized: true
                            enabledCard: !win.busy
                            iconName: "capture"
                            title: qsTr("Capture screen")
                            subtitle: qsTr("Take a screenshot through the desktop portal.")
                            onClicked: screenCapture.capture()
                        }

                        WfLaunchCard {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.fillHeight: true
                            enabledCard: !win.busy
                            iconName: "image"
                            badge: "Ctrl+O"
                            title: qsTr("Open image")
                            subtitle: qsTr("Load a local PNG, JPEG, or BMP from disk.")
                            onClicked: rulerPicker.openFile()
                        }
                    }
                }
            }
        }

        WfStatusBar {
            statusText: win.busy ? qsTr("Working…") : (screenRuler.imageWidth > 0 ? qsTr("Ready") : qsTr("Idle"))
            statusTone: screenRuler.imageWidth > 0 ? "active" : "idle"
            metaText: win.hasSelection
                ? qsTr("Origin: %1, %2 · Width: %3 px · Height: %4 px · Distance: %5 px")
                    .arg(win.selection.x || 0)
                    .arg(win.selection.y || 0)
                    .arg(win.selection.width || 0)
                    .arg(win.selection.height || 0)
                    .arg(Number(win.selection.distance || 0).toFixed(2))
                : (screenRuler.imageWidth > 0 ? qsTr("%1 × %2 px").arg(screenRuler.imageWidth).arg(screenRuler.imageHeight) : "")
            message: screenCapture.busy ? qsTr("Complete the screenshot dialog, or cancel here.") : screenRuler.message

            WfToolGroup {
                padding: 2
                spacing: 1

                WfButton {
                    iconName: "minus"
                    subtle: true
                    compact: true
                    iconSize: 12
                    enabled: win.zoomIndex > 0
                    tooltipText: qsTr("Zoom out")
                    onClicked: win.setZoomIndex(win.zoomIndex - 1)
                }

                WfButton {
                    text: win.zoomLabels[win.zoomIndex]
                    subtle: true
                    compact: true
                    selected: win.zoomIndex !== 0
                    tooltipText: qsTr("Reset zoom to fit")
                    onClicked: win.setZoomIndex(0)
                }

                WfButton {
                    iconName: "plus"
                    subtle: true
                    compact: true
                    iconSize: 12
                    enabled: win.zoomIndex < win.zoomValues.length - 1
                    tooltipText: qsTr("Zoom in")
                    onClicked: win.setZoomIndex(win.zoomIndex + 1)
                }
            }
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rtl
        heading: qsTr("Mantis shortcuts")
        summary: qsTr("Drag across a frozen screenshot or image to measure decoded source-pixel coordinates, width, height, and diagonal distance. Measurements stay locked to source pixels across zoom levels.")
        shortcuts: [
            { keys: "Ctrl+O", action: qsTr("Open an image file") },
            { keys: "Ctrl+C", action: qsTr("Copy measurement") },
            { keys: "? / F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Escape", action: qsTr("Close") }
        ]
    }

    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+O"; enabled: !win.busy && !help.opened; onActivated: rulerPicker.openFile() }
    Shortcut { sequence: "Ctrl+C"; enabled: win.hasSelection && !win.busy && !help.opened; onActivated: screenRuler.copyMeasurement() }
    Shortcut { sequence: "Escape"; enabled: !help.opened; onActivated: win.close() }
}
