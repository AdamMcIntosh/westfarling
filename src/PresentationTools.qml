import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
ApplicationWindow {
 id: win; width: 1080; height: 780; minimumWidth: 760; minimumHeight: 580
 visible: true; title: qsTr("Dragonfly — Presentation Tools"); color: theme.background
 Material.theme: theme.light ? Material.Light : Material.Dark
 Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground; Material.roundedScale: theme.radius
 readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
 LayoutMirroring.enabled: rtl; LayoutMirroring.childrenInherit: true
 property real zoom: 0
 readonly property var zoomValues: [0, 1, 1.5, 2, 4]
 readonly property var widthValues: [3, 6, 10]
 readonly property var paletteColors: ["#ef4444", "#facc15", "#22c55e", "#38bdf8", "#ffffff"]
 readonly property bool busy: presentationLoader.busy || presentationCapture.busy || presentationTools.starting
 function setZoomIndex(idx) {
  const bounded = Math.max(0, Math.min(win.zoomValues.length - 1, idx))
  zoomChoice.currentIndex = bounded
  win.zoom = win.zoomValues[bounded]
  viewport.contentX = Math.max(0, Math.min(viewport.contentX, Math.max(0, viewport.contentWidth - viewport.width)))
  viewport.contentY = Math.max(0, Math.min(viewport.contentY, Math.max(0, viewport.contentHeight - viewport.height)))
 }
 component PlainLabel: Label { textFormat: Text.PlainText; wrapMode: Text.WordWrap; color: theme.foreground }
 component ActionButton: Button {
  id: action; property bool activeTool: false
  leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
  background: Rectangle {
   implicitHeight: 36; radius: theme.radius
   color: action.activeTool ? theme.accent : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, action.down ? 0.14 : (action.hovered && action.enabled ? 0.07 : 0))
   border.width: 1
   border.color: action.activeTool ? theme.accent : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, action.enabled ? 0.32 : 0.14)
  }
  contentItem: Label {
   text: action.text; textFormat: Text.PlainText
   font.bold: action.activeTool
   color: action.activeTool ? theme.accentForeground : theme.foreground
   opacity: action.enabled ? 1 : 0.4
   horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
  }
 }
 onClosing: { presentationCapture.cancel(); presentationLoader.cancel(); presentationTools.stop() }
 ColumnLayout {
  anchors.fill: parent; anchors.margins: 20; spacing: 8
  RowLayout {
   PlainLabel { Layout.fillWidth: true; text: win.title; font.bold: true; font.pixelSize: 24 }
   ActionButton { objectName: "helpButton"; text: qsTr("Help"); onClicked: help.open() }
  }
  PlainLabel { Layout.fillWidth: true; text: qsTr("Present a live shared source or frozen image in this window, with annotations and zoom. Drawings stay in this window and do not draw directly over desktop applications.") }
  Flow {
   Layout.fillWidth: true; spacing: 8
   ActionButton { text: qsTr("Start live sharing"); enabled: !win.busy && !presentationTools.live; onClicked: presentationTools.start() }
   ActionButton { text: qsTr("Capture image"); enabled: !win.busy && !presentationTools.live; onClicked: presentationCapture.capture() }
   ActionButton { text: qsTr("Open image"); enabled: !win.busy && !presentationTools.live; onClicked: presentationPicker.openFile() }
   ActionButton { objectName: "freezeButton"; text: qsTr("Freeze"); enabled: presentationTools.live; onClicked: presentationTools.freeze() }
   ActionButton { objectName: "stopButton"; text: qsTr("Stop and clear"); enabled: presentationTools.live || win.busy || presentationTools.imageWidth > 0; onClicked: { presentationCapture.cancel(); presentationLoader.cancel(); presentationTools.stop() } }
  }
  Flow {
   Layout.fillWidth: true; spacing: 8
   ActionButton { objectName: "tool_pen"; text: qsTr("Pen"); activeTool: presentationTools.tool === "pen"; onClicked: presentationTools.tool = "pen" }
   ActionButton { objectName: "tool_highlighter"; text: qsTr("Highlighter"); activeTool: presentationTools.tool === "highlighter"; onClicked: presentationTools.tool = "highlighter" }
   ActionButton { objectName: "tool_arrow"; text: qsTr("Arrow"); activeTool: presentationTools.tool === "arrow"; onClicked: presentationTools.tool = "arrow" }
   ActionButton { objectName: "tool_line"; text: qsTr("Line"); activeTool: presentationTools.tool === "line"; onClicked: presentationTools.tool = "line" }
   ActionButton { objectName: "tool_rectangle"; text: qsTr("Rectangle"); activeTool: presentationTools.tool === "rectangle"; onClicked: presentationTools.tool = "rectangle" }
   ActionButton { objectName: "tool_pan"; text: qsTr("Pan"); activeTool: presentationTools.tool === "pan"; onClicked: presentationTools.tool = "pan" }
   Row {
    spacing: 6
    Repeater {
     model: win.paletteColors
     Rectangle {
      id: swatch
      required property string modelData
      required property int index
      width: 30; height: 34; radius: Math.min(4, theme.radius); color: "transparent"
      Rectangle {
       anchors.centerIn: parent; width: 26; height: 26; radius: Math.min(4, theme.radius); color: swatch.modelData
       border.width: presentationTools.color === swatch.modelData ? 3 : 1
       border.color: presentationTools.color === swatch.modelData ? theme.accent : theme.foreground
       Rectangle {
        anchors.centerIn: parent; width: 8; height: 8; radius: 4
        visible: presentationTools.color === swatch.modelData
        color: swatch.modelData === "#ffffff" || swatch.modelData === "#facc15" ? "#111827" : "#ffffff"
       }
      }
      MouseArea { objectName: "color_" + swatch.index; anchors.fill: parent; onClicked: presentationTools.color = swatch.modelData }
     }
    }
   }
   RowLayout {
    spacing: 6
    PlainLabel { text: qsTr("Stroke") }
    ComboBox {
     id: widthChoice; objectName: "widthCombo"; Layout.preferredWidth: 120; leftPadding: 0; rightPadding: 0
     Material.roundedScale: theme.radius; currentIndex: 1
     contentItem: PlainLabel { text: widthChoice.displayText; leftPadding: win.rtl ? 36 : 12; rightPadding: win.rtl ? 12 : 36; verticalAlignment: Text.AlignVCenter; maximumLineCount: 1; elide: Text.ElideRight }
     model: [qsTr("Thin"), qsTr("Medium"), qsTr("Thick")]
     onActivated: presentationTools.strokeWidth = win.widthValues[currentIndex]
    }
    PlainLabel { text: qsTr("Zoom") }
    ComboBox {
     id: zoomChoice; objectName: "zoomCombo"; Layout.preferredWidth: 116; leftPadding: 0; rightPadding: 0
     Material.roundedScale: theme.radius
     contentItem: PlainLabel { text: zoomChoice.displayText; leftPadding: win.rtl ? 36 : 12; rightPadding: win.rtl ? 12 : 36; verticalAlignment: Text.AlignVCenter; maximumLineCount: 1; elide: Text.ElideRight }
     model: [qsTr("Fit"), "100%", "150%", "200%", "400%"]
     onActivated: win.setZoomIndex(currentIndex)
    }
   }
  }
  Rectangle {
   Layout.fillWidth: true; Layout.fillHeight: true; color: theme.background; border.color: theme.foreground
   Flickable {
    id: viewport; objectName: "presentationViewport"; anchors.fill: parent; anchors.margins: 1; clip: true
    // Keep image and annotation coordinates in physical source-pixel space across locales.
    LayoutMirroring.enabled: false; LayoutMirroring.childrenInherit: true
    readonly property real factor: win.zoom > 0 ? win.zoom : Math.min(width / Math.max(1, presentationTools.imageWidth), height / Math.max(1, presentationTools.imageHeight), 1)
    contentWidth: Math.max(width, stage.width); contentHeight: Math.max(height, stage.height)
    interactive: presentationTools.tool === "pan" && presentationTools.imageWidth > 0
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
    Item {
     id: stage; objectName: "presentationStage"
     x: Math.max(0, (viewport.width - width) / 2); y: Math.max(0, (viewport.height - height) / 2)
     width: presentationTools.imageWidth * viewport.factor; height: presentationTools.imageHeight * viewport.factor
     Image {
      id: sourceImage; objectName: "presentationImage"; anchors.fill: parent
      source: presentationTools.source; cache: false; smooth: false
     }
     Image {
      id: inkImage; objectName: "presentationInk"; anchors.fill: parent
      source: presentationTools.overlaySource; cache: false; smooth: false
      visible: presentationTools.hasAnnotations
     }
     MouseArea {
      objectName: "drawArea"; anchors.fill: parent
      enabled: !win.busy && presentationTools.imageWidth > 0 && presentationTools.tool !== "pan"
      preventStealing: true; cursorShape: Qt.CrossCursor
      onPressed: function(mouse) { presentationTools.beginStroke(mouse.x / viewport.factor, mouse.y / viewport.factor) }
      onPositionChanged: function(mouse) { if (pressed) presentationTools.updateStroke(mouse.x / viewport.factor, mouse.y / viewport.factor) }
      onReleased: function(mouse) { presentationTools.finishStroke(mouse.x / viewport.factor, mouse.y / viewport.factor) }
      onCanceled: presentationTools.cancelStroke()
     }
    }
   }
   PlainLabel { anchors.centerIn: parent; width: parent.width - 32; horizontalAlignment: Text.AlignHCenter; visible: presentationTools.imageWidth === 0; text: qsTr("No source image. Start sharing, capture once, or open an image.") }
  }
  PlainLabel { Layout.fillWidth: true; Layout.minimumHeight: font.pixelSize * 2; text: presentationTools.message }
  RowLayout {
   BusyIndicator { visible: win.busy; running: visible; Layout.preferredWidth: 28; Layout.preferredHeight: 28 }
   PlainLabel { text: presentationTools.live ? qsTr("LIVE — screen sharing") : qsTr("FROZEN — no live sharing"); color: presentationTools.live ? "#e06060" : theme.foreground }
   PlainLabel { visible: presentationTools.imageWidth > 0; text: qsTr("Source: %1 × %2 px · Drawings: %3").arg(presentationTools.imageWidth).arg(presentationTools.imageHeight).arg(presentationTools.strokeCount) }
   Item { Layout.fillWidth: true }
   ActionButton { objectName: "undoButton"; text: qsTr("Undo"); enabled: presentationTools.canUndo; onClicked: presentationTools.undo() }
   ActionButton { objectName: "redoButton"; text: qsTr("Redo"); enabled: presentationTools.canRedo; onClicked: presentationTools.redo() }
   ActionButton { objectName: "clearDrawingsButton"; text: qsTr("Clear drawings"); enabled: presentationTools.hasAnnotations; onClicked: presentationTools.clearAnnotations() }
  }
 }
 Dialog {
  id: help; objectName: "helpDialog"; anchors.centerIn: Overlay.overlay; width: Math.min(740, win.width - 48); modal: true; focus: true
  title: qsTr("Using Dragonfly"); standardButtons: Dialog.Close
  background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
  contentItem: PlainLabel {
   LayoutMirroring.enabled: win.rtl; LayoutMirroring.childrenInherit: true
   text: qsTr("Dragonfly annotates and zooms a captured source inside its own presentation window. It does not draw directly over desktop windows or forward clicks to the shared application. Move this window off the shared screen or choose a single window when your portal offers one to avoid a mirror effect.\n\nAnnotations use source-image pixel coordinates, so drawings stay aligned while zooming and while same-size live frames arrive. Freeze stops screen sharing and keeps both the last frame and your drawings. If the source changes pixel dimensions, or if you load a new image, drawings are cleared so they never land on the wrong region. Stop and clear stops sharing and clears the image and drawings.\n\nUse Pan or the scrollbars to move around a zoomed view. Live Wayland capture is experimental and uses Qt Multimedia's FFmpeg backend, PipeWire and the ScreenCast portal (up to 10 frames/second and 32 million source pixels). Nothing is recorded or saved to disk by Dragonfly.\n\nP / H / A / L / R / M: Pen, Highlighter, Arrow, Line, Rectangle, Pan · 1–5: colors · Ctrl+Z / Ctrl+Shift+Z: undo and redo · Ctrl+L: clear drawings · Ctrl++ / Ctrl+- / Ctrl+0: zoom · Space: freeze live sharing · Ctrl+O: open image · ? or F1: help · Q or Escape: close")
  }
 }
 Shortcut { sequence: "Ctrl+O"; enabled: !win.busy && !presentationTools.live && !help.visible; onActivated: presentationPicker.openFile() }
 Shortcut { sequence: "Ctrl+Z"; enabled: presentationTools.canUndo && !help.visible; onActivated: presentationTools.undo() }
 Shortcut { sequence: "Ctrl+Shift+Z"; enabled: presentationTools.canRedo && !help.visible; onActivated: presentationTools.redo() }
 Shortcut { sequence: "Ctrl+L"; enabled: presentationTools.hasAnnotations && !help.visible; onActivated: presentationTools.clearAnnotations() }
 Shortcut { sequence: "Space"; enabled: presentationTools.live && !help.visible; onActivated: presentationTools.freeze() }
 Shortcut { sequence: "P"; enabled: !help.visible; onActivated: presentationTools.tool = "pen" }
 Shortcut { sequence: "H"; enabled: !help.visible; onActivated: presentationTools.tool = "highlighter" }
 Shortcut { sequence: "A"; enabled: !help.visible; onActivated: presentationTools.tool = "arrow" }
 Shortcut { sequence: "L"; enabled: !help.visible; onActivated: presentationTools.tool = "line" }
 Shortcut { sequence: "R"; enabled: !help.visible; onActivated: presentationTools.tool = "rectangle" }
 Shortcut { sequence: "M"; enabled: !help.visible; onActivated: presentationTools.tool = "pan" }
 Shortcut { sequence: "1"; enabled: !help.visible; onActivated: presentationTools.color = win.paletteColors[0] }
 Shortcut { sequence: "2"; enabled: !help.visible; onActivated: presentationTools.color = win.paletteColors[1] }
 Shortcut { sequence: "3"; enabled: !help.visible; onActivated: presentationTools.color = win.paletteColors[2] }
 Shortcut { sequence: "4"; enabled: !help.visible; onActivated: presentationTools.color = win.paletteColors[3] }
 Shortcut { sequence: "5"; enabled: !help.visible; onActivated: presentationTools.color = win.paletteColors[4] }
 Shortcut { sequence: "Ctrl++"; enabled: !help.visible; onActivated: win.setZoomIndex(zoomChoice.currentIndex + 1) }
 Shortcut { sequence: "Ctrl+="; enabled: !help.visible; onActivated: win.setZoomIndex(zoomChoice.currentIndex + 1) }
 Shortcut { sequence: "Ctrl+-"; enabled: !help.visible; onActivated: win.setZoomIndex(zoomChoice.currentIndex - 1) }
 Shortcut { sequence: "Ctrl+0"; enabled: !help.visible; onActivated: win.setZoomIndex(0) }
 Shortcut { sequence: "?"; onActivated: help.open() }
 Shortcut { sequence: "F1"; onActivated: help.open() }
 Shortcut { sequence: "Q"; enabled: !help.visible; onActivated: win.close() }
 Shortcut { sequence: "Escape"; enabled: !help.visible; onActivated: win.close() }
}
