import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
ApplicationWindow {
 id: win; width: 1000; height: 740; minimumWidth: 700; minimumHeight: 540
 visible: true; title: qsTr("Mantis — Screen Ruler"); color: theme.background
 Material.theme: theme.light ? Material.Light : Material.Dark
 Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground; Material.roundedScale: theme.radius
 readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
 LayoutMirroring.enabled: rtl; LayoutMirroring.childrenInherit: true
 property real zoom: 0
 readonly property var selection: screenRuler.measurement
 readonly property bool hasSelection: selection.width !== undefined
 readonly property bool busy: screenRuler.busy || screenCapture.busy
 component PlainLabel: Label { textFormat: Text.PlainText; wrapMode: Text.WordWrap; color: theme.foreground }
 component ActionButton: Button { id: action; contentItem: Label { text: action.text; textFormat: Text.PlainText; color: theme.foreground; opacity: action.enabled ? 1 : 0.4; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter } }
 onClosing: function(event) { if (busy) { event.accepted=false; screenCapture.cancel(); screenRuler.cancel() } }
 ColumnLayout {
  anchors.fill: parent; anchors.margins: 20; spacing: 10
  RowLayout {
   PlainLabel { text: win.title; font.pixelSize: 24; font.bold: true; Layout.fillWidth: true }
   ActionButton { text: qsTr("Help"); onClicked: help.open() }
  }
  PlainLabel { Layout.fillWidth: true; text: qsTr("Measure a frozen screenshot or image. Drag to measure; use the scrollbars to pan when zoomed.") }
  RowLayout {
   ActionButton { text: qsTr("Capture screen"); enabled: !win.busy; onClicked: screenCapture.capture() }
   ActionButton { text: qsTr("Open image"); enabled: !win.busy; onClicked: rulerPicker.openFile() }
   ActionButton { text: qsTr("Clear image"); enabled: !win.busy && screenRuler.imageWidth > 0; onClicked: screenRuler.clearImage() }
   Item { Layout.fillWidth: true }
   PlainLabel { text: qsTr("Zoom") }
   ComboBox { id: zoomChoice; Layout.preferredWidth: 140; leftPadding: 0; rightPadding: 0
    contentItem: PlainLabel { text: zoomChoice.displayText; leftPadding: win.rtl ? 36 : 12; rightPadding: win.rtl ? 12 : 36; verticalAlignment: Text.AlignVCenter; maximumLineCount: 1; elide: Text.ElideRight }
    model: [qsTr("Fit"),"100%","200%","400%"]
    onActivated: { win.zoom=[0,1,2,4][currentIndex]; viewport.contentX=0; viewport.contentY=0 }
   }
  }
  Rectangle {
   Layout.fillWidth: true; Layout.fillHeight: true; color: theme.background; border.color: theme.foreground
   Flickable {
    id: viewport; objectName: "rulerViewport"; anchors.fill: parent; anchors.margins: 1; clip: true
    // Keep image geometry in physical left-to-right coordinates in every locale.
    LayoutMirroring.enabled: false; LayoutMirroring.childrenInherit: true
    readonly property real factor: win.zoom > 0 ? win.zoom : Math.min(width / Math.max(1,screenRuler.imageWidth),height / Math.max(1,screenRuler.imageHeight),1)
    contentWidth: Math.max(width,picture.width); contentHeight: Math.max(height,picture.height)
    interactive: false
    ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
    Image {
     id: picture; objectName: "rulerImage"; x: Math.max(0,(viewport.width-width)/2); y: Math.max(0,(viewport.height-height)/2)
     width: screenRuler.imageWidth*viewport.factor; height: screenRuler.imageHeight*viewport.factor
     source: screenRuler.imageSource; cache: false; smooth: false
     Rectangle {
      visible: win.hasSelection; x: (win.selection.x || 0)*viewport.factor; y: (win.selection.y || 0)*viewport.factor
      width: (win.selection.width || 0)*viewport.factor; height: (win.selection.height || 0)*viewport.factor
      color: "#308080ff"; border.color: "#ffffff"; border.width: 1
     }
     Rectangle {
      visible: win.hasSelection; color: "#ff5050"; height: 2
      x: (win.selection.x1 || 0)*viewport.factor; y: (win.selection.y1 || 0)*viewport.factor
      width: (win.selection.distance || 0)*viewport.factor; transformOrigin: Item.TopLeft
      rotation: Math.atan2((win.selection.y2 || 0)-(win.selection.y1 || 0),(win.selection.x2 || 0)-(win.selection.x1 || 0))*180/Math.PI
     }
     MouseArea {
      objectName: "rulerMeasureArea"; anchors.fill: parent; enabled: !win.busy; cursorShape: Qt.CrossCursor
      property real startX: 0; property real startY: 0
      onPressed: function(mouse) { startX=mouse.x/viewport.factor; startY=mouse.y/viewport.factor; screenRuler.select(startX,startY,startX,startY) }
      onPositionChanged: function(mouse) { if(pressed)screenRuler.select(startX,startY,mouse.x/viewport.factor,mouse.y/viewport.factor) }
      onReleased: function(mouse) { screenRuler.select(startX,startY,mouse.x/viewport.factor,mouse.y/viewport.factor) }
     }
    }
   }
   PlainLabel { anchors.centerIn: parent; width: parent.width-32; horizontalAlignment: Text.AlignHCenter; visible: screenRuler.imageWidth===0; text: qsTr("Capture your screen or open an image to begin.") }
  }
  PlainLabel { Layout.fillWidth: true; visible: screenRuler.imageWidth>0; text: qsTr("Image: %1 × %2 px").arg(screenRuler.imageWidth).arg(screenRuler.imageHeight) }
  PlainLabel { Layout.fillWidth: true; Layout.minimumHeight: font.pixelSize * 3; opacity: win.hasSelection ? 1 : 0; text: qsTr("Origin: %1, %2 · Width: %3 px · Height: %4 px · Distance: %5 px").arg(win.selection.x || 0).arg(win.selection.y || 0).arg(win.selection.width || 0).arg(win.selection.height || 0).arg(Number(win.selection.distance || 0).toFixed(2)) }
  PlainLabel { Layout.fillWidth: true; text: screenRuler.message; visible: text.length>0 }
  RowLayout {
   BusyIndicator { running: win.busy; visible: running; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
   PlainLabel { visible: screenCapture.busy; text: qsTr("Complete the screenshot dialog, or cancel here."); Layout.fillWidth: true }
   ActionButton { visible: win.busy; text: qsTr("Cancel"); onClicked: { screenCapture.cancel(); screenRuler.cancel() } }
   Item { Layout.fillWidth: true }
   ActionButton { text: qsTr("Clear measurement"); enabled: win.hasSelection && !win.busy; onClicked: screenRuler.clearSelection() }
   ActionButton { text: qsTr("Copy measurement"); enabled: win.hasSelection && !win.busy; onClicked: screenRuler.copyMeasurement() }
  }
 }
 Dialog {
  id: help; anchors.centerIn: Overlay.overlay; width: Math.min(720,win.width-48); modal: true; focus: true
  title: qsTr("Measuring with Mantis"); standardButtons: Dialog.Close
  background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
  contentItem: PlainLabel { text: qsTr("Capture uses your desktop screenshot portal. Choose the desired region in its dialog if supported, or open an existing screenshot. Nothing is captured on startup.\n\nDrag between two image boundaries. Width and height are absolute differences; distance is the diagonal. Coordinates start at the image's top-left and do not change with zoom. A 10-pixel-wide selection reports 10, not 11.\n\nValues are decoded image pixels, not millimetres or desktop logical coordinates. Mixed-scale captures may be resampled by the provider. Use one monitor or region for reliable source-pixel measurements.\n\nThis version measures a frozen image. Automatic edge detection and a live desktop overlay are not yet available. Captures stay in memory here, but the screenshot portal may keep its own file. Clear image releases this tool's copy.\n\nCtrl+O: open image · Ctrl+C: copy measurement · Escape: close") }
 }
 Shortcut { sequence: "F1"; onActivated: help.open() }
 Shortcut { sequence: "Ctrl+O"; enabled: !win.busy && !help.visible; onActivated: rulerPicker.openFile() }
 Shortcut { sequence: "Ctrl+C"; enabled: win.hasSelection && !win.busy && !help.visible; onActivated: screenRuler.copyMeasurement() }
 Shortcut { sequence: "Escape"; enabled: !help.visible; onActivated: win.close() }
}
