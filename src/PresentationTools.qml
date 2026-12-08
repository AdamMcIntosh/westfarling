import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1120
    height: 780
    minimumWidth: 820
    minimumHeight: 560
    visible: true
    title: qsTr("Dragonfly — Presentation Tools")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool compactBar: win.width < 980
    readonly property bool busy: presentationLoader.busy || presentationCapture.busy || presentationTools.starting

    property int zoomIndex: 0
    readonly property real zoom: win.zoomValues[win.zoomIndex]
    readonly property var zoomValues: [0, 1, 1.5, 2, 4]
    readonly property var zoomLabels: [qsTr("Fit"), "100%", "150%", "200%", "400%"]
    readonly property var widthValues: [3, 6, 10]
    readonly property var widthVisuals: [4, 7, 11]
    readonly property var widthLabels: [qsTr("Thin"), qsTr("Medium"), qsTr("Thick")]
    readonly property var paletteColors: ["#ef4444", "#facc15", "#22c55e", "#38bdf8", "#ffffff"]

    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    function setZoomIndex(idx) {
        const bounded = Math.max(0, Math.min(win.zoomValues.length - 1, idx))
        win.zoomIndex = bounded
        viewport.contentX = Math.max(0, Math.min(viewport.contentX, Math.max(0, viewport.contentWidth - viewport.width)))
        viewport.contentY = Math.max(0, Math.min(viewport.contentY, Math.max(0, viewport.contentHeight - viewport.height)))
    }

    onClosing: {
        presentationCapture.cancel()
        presentationLoader.cancel()
        presentationTools.stop()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Single compact studio bar: source actions on the leading edge,
        // grouped annotation instruments in the center, shortcuts on the end.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 52
            color: theme.background

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 10

                Row {
                    spacing: 6

                    WfButton {
                        objectName: "startShareButton"
                        visible: !presentationTools.live
                        iconName: "cast"
                        text: win.compactBar ? "" : qsTr("Live share")
                        tooltipText: qsTr("Start live sharing")
                        primary: presentationTools.imageWidth === 0
                        enabled: !win.busy
                        onClicked: presentationTools.start()
                    }

                    WfButton {
                        objectName: "captureButton"
                        visible: !presentationTools.live
                        iconName: "capture"
                        text: win.compactBar ? "" : qsTr("Capture")
                        tooltipText: qsTr("Capture image")
                        enabled: !win.busy
                        onClicked: presentationCapture.capture()
                    }

                    WfButton {
                        objectName: "openButton"
                        visible: !presentationTools.live
                        iconName: "image"
                        text: win.compactBar ? "" : qsTr("Open")
                        tooltipText: qsTr("Open image")
                        shortcutHint: "Ctrl+O"
                        enabled: !win.busy
                        onClicked: presentationPicker.openFile()
                    }

                    WfButton {
                        objectName: "freezeButton"
                        visible: presentationTools.live
                        iconName: "freeze"
                        text: qsTr("Freeze")
                        shortcutHint: "Space"
                        primary: true
                        onClicked: presentationTools.freeze()
                    }

                    WfButton {
                        objectName: "stopButton"
                        visible: presentationTools.live || win.busy || presentationTools.imageWidth > 0
                        iconName: presentationTools.live ? "stop" : "close"
                        text: presentationTools.live && !win.compactBar ? qsTr("Stop") : ""
                        tooltipText: qsTr("Stop and clear")
                        danger: true
                        onClicked: {
                            presentationCapture.cancel()
                            presentationLoader.cancel()
                            presentationTools.stop()
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                Row {
                    spacing: 8

                    WfToolGroup {
                        WfButton {
                            objectName: "tool_pen"
                            iconName: "pen"
                            subtle: true
                            compact: true
                            selected: presentationTools.tool === "pen"
                            tooltipText: qsTr("Pen")
                            shortcutHint: "P"
                            onClicked: presentationTools.tool = "pen"
                        }
                        WfButton {
                            objectName: "tool_highlighter"
                            iconName: "highlighter"
                            subtle: true
                            compact: true
                            selected: presentationTools.tool === "highlighter"
                            tooltipText: qsTr("Highlighter")
                            shortcutHint: "H"
                            onClicked: presentationTools.tool = "highlighter"
                        }
                        WfButton {
                            objectName: "tool_arrow"
                            iconName: "arrow"
                            subtle: true
                            compact: true
                            selected: presentationTools.tool === "arrow"
                            tooltipText: qsTr("Arrow")
                            shortcutHint: "A"
                            onClicked: presentationTools.tool = "arrow"
                        }
                        WfButton {
                            objectName: "tool_line"
                            iconName: "line"
                            subtle: true
                            compact: true
                            selected: presentationTools.tool === "line"
                            tooltipText: qsTr("Line")
                            shortcutHint: "L"
                            onClicked: presentationTools.tool = "line"
                        }
                        WfButton {
                            objectName: "tool_rectangle"
                            iconName: "rectangle"
                            subtle: true
                            compact: true
                            selected: presentationTools.tool === "rectangle"
                            tooltipText: qsTr("Rectangle")
                            shortcutHint: "R"
                            onClicked: presentationTools.tool = "rectangle"
                        }
                        WfButton {
                            objectName: "tool_pan"
                            iconName: "pan"
                            subtle: true
                            compact: true
                            selected: presentationTools.tool === "pan"
                            tooltipText: qsTr("Pan")
                            shortcutHint: "M"
                            onClicked: presentationTools.tool = "pan"
                        }
                    }

                    WfToolGroup {
                        spacing: 3
                        padding: 3

                        Repeater {
                            model: win.paletteColors
                            Item {
                                id: swatch
                                required property string modelData
                                required property int index
                                readonly property bool active: presentationTools.color === swatch.modelData
                                width: 26
                                height: 28

                                // True circles retain a circular radius per Omarchy's corner rule.
                                Rectangle {
                                    anchors.centerIn: parent
                                    width: 22
                                    height: 22
                                    radius: 11
                                    color: "transparent"
                                    border.width: swatch.active ? 1.5 : 0
                                    border.color: theme.foreground
                                }

                                Rectangle {
                                    anchors.centerIn: parent
                                    width: swatch.active ? 14 : (swatchMouse.containsMouse ? 17 : 15)
                                    height: width
                                    radius: width / 2
                                    color: swatch.modelData
                                    border.width: 1
                                    border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b,
                                                          swatch.modelData === "#ffffff" && theme.light ? 0.35 : 0.18)
                                    Behavior on width { NumberAnimation { duration: 100; easing.type: Easing.OutCubic } }
                                }

                                MouseArea {
                                    id: swatchMouse
                                    objectName: "color_" + swatch.index
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: presentationTools.color = swatch.modelData
                                }
                            }
                        }
                    }

                    WfToolGroup {
                        Repeater {
                            model: win.widthValues
                            AbstractButton {
                                id: nibBtn
                                required property int modelData
                                required property int index
                                readonly property bool active: presentationTools.strokeWidth === nibBtn.modelData
                                objectName: "stroke_" + nibBtn.index
                                implicitWidth: 28
                                implicitHeight: 28
                                hoverEnabled: true
                                focusPolicy: Qt.NoFocus
                                onClicked: presentationTools.strokeWidth = nibBtn.modelData

                                background: Rectangle {
                                    radius: Math.min(4, theme.radius)
                                    color: nibBtn.active
                                        ? theme.accent
                                        : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b,
                                                  nibBtn.down ? 0.15 : (nibBtn.hovered ? 0.08 : 0.0))
                                }

                                contentItem: Item {
                                    Rectangle {
                                        anchors.centerIn: parent
                                        width: win.widthVisuals[nibBtn.index]
                                        height: width
                                        radius: width / 2
                                        color: nibBtn.active ? theme.accentForeground : theme.foreground
                                        opacity: nibBtn.active || nibBtn.hovered ? 1.0 : 0.75
                                    }
                                }

                                ToolTip {
                                    visible: nibBtn.hovered
                                    delay: 350
                                    padding: 7
                                    background: Rectangle {
                                        color: theme.background
                                        border.width: 1
                                        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.2)
                                        radius: Math.min(4, theme.radius)
                                    }
                                    contentItem: Label {
                                        text: win.widthLabels[nibBtn.index]
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        color: theme.foreground
                                    }
                                }
                            }
                        }
                    }

                    WfToolGroup {
                        WfButton {
                            objectName: "undoButton"
                            iconName: "undo"
                            subtle: true
                            compact: true
                            enabled: presentationTools.canUndo
                            tooltipText: qsTr("Undo")
                            shortcutHint: "Ctrl+Z"
                            onClicked: presentationTools.undo()
                        }
                        WfButton {
                            objectName: "redoButton"
                            iconName: "redo"
                            subtle: true
                            compact: true
                            enabled: presentationTools.canRedo
                            tooltipText: qsTr("Redo")
                            shortcutHint: "Ctrl+Shift+Z"
                            onClicked: presentationTools.redo()
                        }
                        WfButton {
                            objectName: "clearDrawingsButton"
                            iconName: "clear"
                            subtle: true
                            compact: true
                            danger: true
                            enabled: presentationTools.hasAnnotations
                            tooltipText: qsTr("Clear drawings")
                            shortcutHint: "Ctrl+L"
                            onClicked: presentationTools.clearAnnotations()
                        }
                    }
                }

                Item { Layout.fillWidth: true }

                WfButton {
                    objectName: "helpButton"
                    iconName: "help"
                    subtle: true
                    tooltipText: qsTr("Keyboard shortcuts")
                    shortcutHint: "?"
                    onClicked: help.opened ? help.close() : help.open()
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.09)
            }
        }

        // Studio stage: recessed dot-grid artboard holding either the active
        // presentation canvas or the centered launchpad cards when empty.
        WfStageBackdrop {
            Layout.fillWidth: true
            Layout.fillHeight: true

            Flickable {
                id: viewport
                objectName: "presentationViewport"
                anchors.fill: parent
                clip: true
                visible: presentationTools.imageWidth > 0

                // Keep image and annotation coordinates in physical source-pixel space across locales.
                LayoutMirroring.enabled: false
                LayoutMirroring.childrenInherit: true

                readonly property real pad: 24
                readonly property real factor: win.zoom > 0
                    ? win.zoom
                    : Math.min(Math.max(1, width - pad * 2) / Math.max(1, presentationTools.imageWidth),
                               Math.max(1, height - pad * 2) / Math.max(1, presentationTools.imageHeight),
                               1)
                contentWidth: Math.max(width, stage.width + pad * 2)
                contentHeight: Math.max(height, stage.height + pad * 2)
                interactive: presentationTools.tool === "pan" && presentationTools.imageWidth > 0
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                Item {
                    id: stage
                    objectName: "presentationStage"
                    x: Math.max(viewport.pad, (viewport.width - width) / 2)
                    y: Math.max(viewport.pad, (viewport.height - height) / 2)
                    width: presentationTools.imageWidth * viewport.factor
                    height: presentationTools.imageHeight * viewport.factor

                    Rectangle {
                        anchors.fill: parent
                        anchors.margins: -1
                        color: theme.background
                        border.width: 1
                        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.16)
                    }

                    Image {
                        id: sourceImage
                        objectName: "presentationImage"
                        anchors.fill: parent
                        source: presentationTools.source
                        cache: false
                        smooth: false
                    }

                    Image {
                        id: inkImage
                        objectName: "presentationInk"
                        anchors.fill: parent
                        source: presentationTools.overlaySource
                        cache: false
                        smooth: false
                        visible: presentationTools.hasAnnotations
                    }

                    MouseArea {
                        objectName: "drawArea"
                        anchors.fill: parent
                        enabled: !win.busy && presentationTools.imageWidth > 0 && presentationTools.tool !== "pan"
                        preventStealing: true
                        cursorShape: Qt.CrossCursor
                        onPressed: function(mouse) {
                            presentationTools.beginStroke(mouse.x / viewport.factor, mouse.y / viewport.factor)
                        }
                        onPositionChanged: function(mouse) {
                            if (pressed)
                                presentationTools.updateStroke(mouse.x / viewport.factor, mouse.y / viewport.factor)
                        }
                        onReleased: function(mouse) {
                            presentationTools.finishStroke(mouse.x / viewport.factor, mouse.y / viewport.factor)
                        }
                        onCanceled: presentationTools.cancelStroke()
                    }
                }
            }

            Item {
                anchors.fill: parent
                visible: presentationTools.imageWidth === 0

                ColumnLayout {
                    anchors.centerIn: parent
                    width: Math.min(690, parent.width - 48)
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
                            name: "present"
                            size: 22
                            color: theme.accent
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: qsTr("Present & annotate")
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
                        text: qsTr("Stream a live screen or window, capture a still frame, or open an image to draw and zoom inside this studio window.")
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
                            objectName: "launchShareCard"
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.fillHeight: true
                            emphasized: true
                            enabledCard: !win.busy
                            iconName: "cast"
                            title: qsTr("Live share")
                            subtitle: qsTr("Stream a window or display via the desktop portal.")
                            onClicked: presentationTools.start()
                        }

                        WfLaunchCard {
                            objectName: "launchCaptureCard"
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.fillHeight: true
                            enabledCard: !win.busy
                            iconName: "capture"
                            title: qsTr("Capture image")
                            subtitle: qsTr("Grab a single screenshot to mark up right away.")
                            onClicked: presentationCapture.capture()
                        }

                        WfLaunchCard {
                            objectName: "launchOpenCard"
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.fillHeight: true
                            enabledCard: !win.busy
                            iconName: "image"
                            badge: "Ctrl+O"
                            title: qsTr("Open image")
                            subtitle: qsTr("Load a slide, diagram, or screenshot from disk.")
                            onClicked: presentationPicker.openFile()
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        Layout.topMargin: 4
                        horizontalAlignment: Text.AlignHCenter
                        text: qsTr("Annotations stay inside this window and never alter files on disk.")
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        color: theme.foreground
                        opacity: 0.48
                        wrapMode: Text.Wrap
                    }
                }
            }
        }

        // Slim status and zoom footer bar.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 36
            color: theme.background

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 1
                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.09)
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 10

                Rectangle {
                    implicitWidth: statusRow.implicitWidth + 16
                    implicitHeight: 22
                    radius: Math.min(4, theme.radius)
                    color: presentationTools.live
                        ? Qt.rgba(0.94, 0.27, 0.27, 0.14)
                        : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.055)

                    Row {
                        id: statusRow
                        anchors.centerIn: parent
                        spacing: 6

                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 7
                            height: 7
                            radius: 3.5
                            color: presentationTools.live
                                ? (theme.colors.red || "#ef4444")
                                : (presentationTools.imageWidth > 0
                                    ? theme.accent
                                    : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.35))
                        }

                        Label {
                            anchors.verticalCenter: parent.verticalCenter
                            text: win.busy
                                ? qsTr("Working…")
                                : (presentationTools.live
                                    ? qsTr("Live")
                                    : (presentationTools.imageWidth > 0 ? qsTr("Frozen") : qsTr("Idle")))
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                            color: presentationTools.live ? (theme.colors.red || "#ef4444") : theme.foreground
                        }
                    }
                }

                Label {
                    visible: presentationTools.imageWidth > 0
                    text: presentationTools.strokeCount > 0
                        ? qsTr("%1 × %2 px · Drawings: %3").arg(presentationTools.imageWidth).arg(presentationTools.imageHeight).arg(presentationTools.strokeCount)
                        : qsTr("%1 × %2 px").arg(presentationTools.imageWidth).arg(presentationTools.imageHeight)
                    textFormat: Text.PlainText
                    font.pixelSize: 12
                    color: theme.foreground
                    opacity: 0.62
                }

                Label {
                    Layout.fillWidth: true
                    text: presentationTools.message
                    textFormat: Text.PlainText
                    font.pixelSize: 12
                    color: theme.foreground
                    opacity: 0.72
                    elide: Text.ElideRight
                    maximumLineCount: 1
                }

                WfToolGroup {
                    padding: 2
                    spacing: 1

                    WfButton {
                        objectName: "zoomOutButton"
                        iconName: "minus"
                        subtle: true
                        compact: true
                        iconSize: 12
                        enabled: win.zoomIndex > 0
                        tooltipText: qsTr("Zoom out")
                        shortcutHint: "Ctrl+-"
                        onClicked: win.setZoomIndex(win.zoomIndex - 1)
                    }

                    WfButton {
                        objectName: "zoomFitButton"
                        text: win.zoomLabels[win.zoomIndex]
                        subtle: true
                        compact: true
                        selected: win.zoomIndex !== 0
                        tooltipText: qsTr("Reset zoom to fit")
                        shortcutHint: "Ctrl+0"
                        onClicked: win.setZoomIndex(0)
                    }

                    WfButton {
                        objectName: "zoomInButton"
                        iconName: "plus"
                        subtle: true
                        compact: true
                        iconSize: 12
                        enabled: win.zoomIndex < win.zoomValues.length - 1
                        tooltipText: qsTr("Zoom in")
                        shortcutHint: "Ctrl++"
                        onClicked: win.setZoomIndex(win.zoomIndex + 1)
                    }
                }
            }
        }
    }

    WfHelpOverlay {
        id: help
        objectName: "helpDialog"
        rtl: win.rtl
        heading: qsTr("Dragonfly shortcuts")
        summary: qsTr("Dragonfly presents and annotates a live shared source or still image inside this window without drawing over desktop apps or saving anything to disk. Freeze retains the last frame and drawings; source dimension changes clear drawings so annotations never land on the wrong region.")
        shortcuts: [
            { keys: "P / H / A / L / R", action: qsTr("Pen, Highlighter, Arrow, Line, Rectangle") },
            { keys: "M", action: qsTr("Pan around a zoomed canvas") },
            { keys: "1 – 5", action: qsTr("Select ink color") },
            { keys: "Ctrl+Z / Ctrl+Shift+Z", action: qsTr("Undo or redo drawing") },
            { keys: "Ctrl+L", action: qsTr("Clear all drawings") },
            { keys: "Ctrl++ / Ctrl+- / Ctrl+0", action: qsTr("Zoom in, zoom out, or fit to window") },
            { keys: "Space", action: qsTr("Freeze active live screen sharing") },
            { keys: "Ctrl+O", action: qsTr("Open an image file") },
            { keys: "? / F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Q / Escape", action: qsTr("Close Dragonfly") }
        ]
    }

    Shortcut { sequence: "Ctrl+O"; enabled: !win.busy && !presentationTools.live && !help.opened; onActivated: presentationPicker.openFile() }
    Shortcut { sequence: "Ctrl+Z"; enabled: presentationTools.canUndo && !help.opened; onActivated: presentationTools.undo() }
    Shortcut { sequence: "Ctrl+Shift+Z"; enabled: presentationTools.canRedo && !help.opened; onActivated: presentationTools.redo() }
    Shortcut { sequence: "Ctrl+L"; enabled: presentationTools.hasAnnotations && !help.opened; onActivated: presentationTools.clearAnnotations() }
    Shortcut { sequence: "Space"; enabled: presentationTools.live && !help.opened; onActivated: presentationTools.freeze() }
    Shortcut { sequence: "P"; enabled: !help.opened; onActivated: presentationTools.tool = "pen" }
    Shortcut { sequence: "H"; enabled: !help.opened; onActivated: presentationTools.tool = "highlighter" }
    Shortcut { sequence: "A"; enabled: !help.opened; onActivated: presentationTools.tool = "arrow" }
    Shortcut { sequence: "L"; enabled: !help.opened; onActivated: presentationTools.tool = "line" }
    Shortcut { sequence: "R"; enabled: !help.opened; onActivated: presentationTools.tool = "rectangle" }
    Shortcut { sequence: "M"; enabled: !help.opened; onActivated: presentationTools.tool = "pan" }
    Shortcut { sequence: "1"; enabled: !help.opened; onActivated: presentationTools.color = win.paletteColors[0] }
    Shortcut { sequence: "2"; enabled: !help.opened; onActivated: presentationTools.color = win.paletteColors[1] }
    Shortcut { sequence: "3"; enabled: !help.opened; onActivated: presentationTools.color = win.paletteColors[2] }
    Shortcut { sequence: "4"; enabled: !help.opened; onActivated: presentationTools.color = win.paletteColors[3] }
    Shortcut { sequence: "5"; enabled: !help.opened; onActivated: presentationTools.color = win.paletteColors[4] }
    Shortcut { sequence: "Ctrl++"; enabled: !help.opened; onActivated: win.setZoomIndex(win.zoomIndex + 1) }
    Shortcut { sequence: "Ctrl+="; enabled: !help.opened; onActivated: win.setZoomIndex(win.zoomIndex + 1) }
    Shortcut { sequence: "Ctrl+-"; enabled: !help.opened; onActivated: win.setZoomIndex(win.zoomIndex - 1) }
    Shortcut { sequence: "Ctrl+0"; enabled: !help.opened; onActivated: win.setZoomIndex(0) }
    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Q"; enabled: !help.opened; onActivated: win.close() }
    Shortcut { sequence: "Escape"; enabled: !help.opened; onActivated: win.close() }
}
