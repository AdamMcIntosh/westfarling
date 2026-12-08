import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1040
    height: 740
    minimumWidth: 740
    minimumHeight: 540
    visible: true
    title: qsTr("Hummingbird — Crop Preview")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool compactBar: win.width < 840
    readonly property bool busy: cropLoader.busy || cropCapture.busy || cropPreview.starting
    readonly property var crop: cropPreview.crop
    readonly property bool hasCrop: win.crop.width > 0 && win.crop.height > 0

    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    onClosing: {
        cropCapture.cancel()
        cropLoader.cancel()
        cropPreview.stop()
        preview.close()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        WfTopBar {
            iconName: "crop"
            title: win.compactBar ? "" : qsTr("Hummingbird")

            Row {
                spacing: 6

                WfButton {
                    visible: !cropPreview.live
                    iconName: "cast"
                    text: qsTr("Live share")
                    tooltipText: qsTr("Start live sharing")
                    primary: cropPreview.imageWidth === 0
                    enabled: !win.busy
                    onClicked: cropPreview.start()
                }

                WfButton {
                    visible: !cropPreview.live
                    iconName: "capture"
                    text: win.compactBar ? "" : qsTr("Capture")
                    tooltipText: qsTr("Capture image")
                    enabled: !win.busy
                    onClicked: cropCapture.capture()
                }

                WfButton {
                    visible: !cropPreview.live
                    iconName: "image"
                    text: win.compactBar ? "" : qsTr("Open")
                    tooltipText: qsTr("Open image")
                    shortcutHint: "Ctrl+O"
                    enabled: !win.busy
                    onClicked: cropPicker.openFile()
                }

                WfButton {
                    visible: cropPreview.live
                    iconName: "freeze"
                    text: qsTr("Freeze")
                    primary: true
                    onClicked: cropPreview.freeze()
                }

                WfButton {
                    visible: cropPreview.live || win.busy || cropPreview.imageWidth > 0
                    iconName: cropPreview.live ? "stop" : "close"
                    text: cropPreview.live ? qsTr("Stop") : ""
                    tooltipText: qsTr("Stop and clear")
                    danger: true
                    onClicked: {
                        cropCapture.cancel()
                        cropLoader.cancel()
                        cropPreview.stop()
                        preview.close()
                    }
                }
            }

            Item { Layout.fillWidth: true }

            WfButton {
                iconName: "window"
                text: qsTr("Open crop preview")
                primary: win.hasCrop
                enabled: win.hasCrop
                onClicked: {
                    preview.show()
                    preview.raise()
                    preview.requestActivate()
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

            Item {
                id: viewport
                anchors.fill: parent
                anchors.margins: 20
                clip: true
                visible: cropPreview.imageWidth > 0
                LayoutMirroring.enabled: false
                LayoutMirroring.childrenInherit: true

                readonly property real factor: Math.min(width / Math.max(1, cropPreview.imageWidth),
                                                        height / Math.max(1, cropPreview.imageHeight),
                                                        1)

                Image {
                    id: sourceImage
                    objectName: "cropImage"
                    anchors.centerIn: parent
                    width: cropPreview.imageWidth * viewport.factor
                    height: cropPreview.imageHeight * viewport.factor
                    source: cropPreview.source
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
                        visible: win.hasCrop
                        x: win.crop.x * viewport.factor
                        y: win.crop.y * viewport.factor
                        width: win.crop.width * viewport.factor
                        height: win.crop.height * viewport.factor
                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                        border.width: 2
                        border.color: theme.accent
                    }

                    MouseArea {
                        objectName: "cropArea"
                        anchors.fill: parent
                        enabled: !win.busy
                        cursorShape: Qt.CrossCursor
                        property real startX: 0
                        property real startY: 0
                        onPressed: function(mouse) {
                            startX = mouse.x / viewport.factor
                            startY = mouse.y / viewport.factor
                            cropPreview.select(startX, startY, startX, startY)
                        }
                        onPositionChanged: function(mouse) {
                            if (pressed)
                                cropPreview.select(startX, startY, mouse.x / viewport.factor, mouse.y / viewport.factor)
                        }
                        onReleased: function(mouse) {
                            cropPreview.select(startX, startY, mouse.x / viewport.factor, mouse.y / viewport.factor)
                        }
                    }
                }
            }

            Item {
                anchors.fill: parent
                visible: cropPreview.imageWidth === 0

                ColumnLayout {
                    anchors.centerIn: parent
                    width: Math.min(680, parent.width - 48)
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
                            name: "crop"
                            size: 22
                            color: theme.accent
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: qsTr("Crop & monitor a region")
                        textFormat: Text.PlainText
                        font.pixelSize: 21
                        font.weight: Font.DemiBold
                        color: theme.foreground
                        wrapMode: Text.Wrap
                    }

                    Label {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.maximumWidth: 500
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: qsTr("Choose a live shared source or still image, drag a region on the canvas, and pop out a clean floating preview window.")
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
                            iconName: "cast"
                            title: qsTr("Live share")
                            subtitle: qsTr("Stream a window or display via the desktop portal.")
                            onClicked: cropPreview.start()
                        }

                        WfLaunchCard {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.fillHeight: true
                            enabledCard: !win.busy
                            iconName: "capture"
                            title: qsTr("Capture image")
                            subtitle: qsTr("Grab a single screenshot and crop a region.")
                            onClicked: cropCapture.capture()
                        }

                        WfLaunchCard {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.fillHeight: true
                            enabledCard: !win.busy
                            iconName: "image"
                            badge: "Ctrl+O"
                            title: qsTr("Open image")
                            subtitle: qsTr("Load a slide, diagram, or screenshot from disk.")
                            onClicked: cropPicker.openFile()
                        }
                    }
                }
            }
        }

        WfStatusBar {
            statusText: win.busy ? qsTr("Working…") : (cropPreview.live ? qsTr("Live") : (cropPreview.imageWidth > 0 ? qsTr("Frozen") : qsTr("Idle")))
            statusTone: cropPreview.live ? "live" : (cropPreview.imageWidth > 0 ? "active" : "idle")
            metaText: win.hasCrop ? qsTr("Crop: %1, %2 · %3 × %4 px").arg(win.crop.x).arg(win.crop.y).arg(win.crop.width).arg(win.crop.height) : ""
            message: cropPreview.message
        }
    }

    Window {
        id: preview
        objectName: "croppedPreview"
        visible: false
        width: 500
        height: 340
        minimumWidth: 220
        minimumHeight: 160
        title: qsTr("Hummingbird — Cropped preview")
        color: theme.background

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            WfTopBar {
                iconName: "crop"
                title: cropPreview.live ? qsTr("Live") : qsTr("Frozen")

                Item { Layout.fillWidth: true }

                WfButton {
                    visible: cropPreview.live
                    iconName: "freeze"
                    compact: true
                    text: qsTr("Freeze")
                    primary: true
                    onClicked: cropPreview.freeze()
                }

                WfButton {
                    iconName: "stop"
                    compact: true
                    danger: true
                    text: qsTr("Stop")
                    tooltipText: qsTr("Stop and clear")
                    onClicked: {
                        cropPreview.stop()
                        preview.close()
                    }
                }
            }

            WfStageBackdrop {
                Layout.fillWidth: true
                Layout.fillHeight: true

                Item {
                    id: cropViewport
                    anchors.fill: parent
                    anchors.margins: 8
                    clip: true
                    LayoutMirroring.enabled: false
                    LayoutMirroring.childrenInherit: true
                    readonly property real factor: Math.min(width / Math.max(1, win.crop.width),
                                                            height / Math.max(1, win.crop.height))

                    Item {
                        width: win.crop.width * cropViewport.factor
                        height: win.crop.height * cropViewport.factor
                        anchors.centerIn: parent
                        clip: true

                        Image {
                            source: cropPreview.cropSource
                            cache: false
                            smooth: false
                            x: -win.crop.x * cropViewport.factor
                            y: -win.crop.y * cropViewport.factor
                            width: cropPreview.imageWidth * cropViewport.factor
                            height: cropPreview.imageHeight * cropViewport.factor
                        }
                    }
                }
            }
        }

        onClosing: {
            if (cropPreview.live || cropPreview.starting)
                cropPreview.freeze()
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rtl
        heading: qsTr("Hummingbird shortcuts")
        summary: qsTr("Drag a rectangle over a live shared source or still image, then pop out a floating cropped preview window. Preview clicks never forward input to the source app; Freeze retains the last frame, and Stop clears captured images.")
        shortcuts: [
            { keys: "Ctrl+O", action: qsTr("Open an image file") },
            { keys: "? / F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Escape", action: qsTr("Close Hummingbird") }
        ]
    }

    Shortcut { sequence: "Ctrl+O"; enabled: !win.busy && !cropPreview.live && !help.opened; onActivated: cropPicker.openFile() }
    Shortcut { sequence: "Escape"; enabled: !help.opened; onActivated: win.close() }
    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
}
