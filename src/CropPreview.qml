import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
ApplicationWindow {
 id: win; width: 1000; height: 720; minimumWidth: 720; minimumHeight: 540
 visible: true; title: qsTr("Hummingbird — Crop Preview"); color: theme.background
 Material.theme: theme.light ? Material.Light : Material.Dark
 Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground; Material.roundedScale: theme.radius
 readonly property bool rtl: Qt.application.layoutDirection===Qt.RightToLeft
 LayoutMirroring.enabled: rtl; LayoutMirroring.childrenInherit: true
 readonly property bool busy: cropLoader.busy || cropCapture.busy || cropPreview.starting
 readonly property var crop: cropPreview.crop
 component PlainLabel: Label { textFormat: Text.PlainText; wrapMode: Text.WordWrap; color: theme.foreground }
 component ActionButton: Button { id: action; contentItem: Label { text: action.text; textFormat: Text.PlainText; color: theme.foreground; opacity: action.enabled?1:0.4; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter } }
 onClosing: { cropCapture.cancel(); cropLoader.cancel(); cropPreview.stop(); preview.close() }
 ColumnLayout {
  anchors.fill: parent; anchors.margins: 20; spacing: 10
  RowLayout {
   PlainLabel { Layout.fillWidth: true; text: win.title; font.bold: true; font.pixelSize: 24 }
   ActionButton { text: qsTr("Help"); onClicked: help.open() }
  }
  PlainLabel { Layout.fillWidth: true; text: qsTr("Choose a source, drag a rectangle, then open the cropped preview. Preview clicks do not control the source application.") }
  Flow {
   Layout.fillWidth: true; spacing: 8
   ActionButton { text: qsTr("Start live sharing"); enabled: !win.busy && !cropPreview.live; onClicked: cropPreview.start() }
   ActionButton { text: qsTr("Capture image"); enabled: !win.busy && !cropPreview.live; onClicked: cropCapture.capture() }
   ActionButton { text: qsTr("Open image"); enabled: !win.busy && !cropPreview.live; onClicked: cropPicker.openFile() }
   ActionButton { text: qsTr("Freeze"); enabled: cropPreview.live; onClicked: cropPreview.freeze() }
   ActionButton { text: qsTr("Stop and clear"); enabled: cropPreview.live || win.busy || cropPreview.imageWidth>0; onClicked: { cropCapture.cancel(); cropLoader.cancel(); cropPreview.stop(); preview.close() } }
  }
  Rectangle {
   Layout.fillWidth: true; Layout.fillHeight: true; color: theme.background; border.color: theme.foreground
   Item {
    id: viewport; anchors.fill: parent; anchors.margins: 1; clip: true
    LayoutMirroring.enabled: false; LayoutMirroring.childrenInherit: true
    readonly property real factor: Math.min(width/Math.max(1,cropPreview.imageWidth),height/Math.max(1,cropPreview.imageHeight),1)
    Image {
     id: sourceImage; objectName: "cropImage"; anchors.centerIn: parent
     width: cropPreview.imageWidth*viewport.factor; height: cropPreview.imageHeight*viewport.factor
     source: cropPreview.source; cache: false; smooth: false
     Rectangle { x: win.crop.x*viewport.factor; y: win.crop.y*viewport.factor; width: win.crop.width*viewport.factor; height: win.crop.height*viewport.factor; color: "#308080ff"; border.color: "#ffffff"; visible: win.crop.width>0 && win.crop.height>0 }
     MouseArea {
      objectName: "cropArea"; anchors.fill: parent; enabled: !win.busy; cursorShape: Qt.CrossCursor
      property real startX: 0; property real startY: 0
      onPressed: function(mouse){startX=mouse.x/viewport.factor;startY=mouse.y/viewport.factor;cropPreview.select(startX,startY,startX,startY)}
      onPositionChanged: function(mouse){if(pressed)cropPreview.select(startX,startY,mouse.x/viewport.factor,mouse.y/viewport.factor)}
      onReleased: function(mouse){cropPreview.select(startX,startY,mouse.x/viewport.factor,mouse.y/viewport.factor)}
     }
    }
   }
   PlainLabel { anchors.centerIn: parent; width: parent.width-32; horizontalAlignment: Text.AlignHCenter; visible: cropPreview.imageWidth===0; text: qsTr("No source image. Start sharing, capture once, or open an image.") }
  }
  PlainLabel { Layout.fillWidth: true; Layout.minimumHeight: font.pixelSize*3; text: qsTr("Crop: %1, %2 · %3 × %4 px").arg(win.crop.x).arg(win.crop.y).arg(win.crop.width).arg(win.crop.height) }
  PlainLabel { Layout.fillWidth: true; Layout.minimumHeight: font.pixelSize*3; text: cropPreview.message }
  RowLayout {
   BusyIndicator { visible: win.busy; running: visible; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
   PlainLabel { text: cropPreview.live ? qsTr("LIVE — screen sharing") : qsTr("FROZEN — no live sharing"); color: cropPreview.live ? "#e06060" : theme.foreground }
   Item { Layout.fillWidth: true }
   ActionButton { text: qsTr("Open crop preview"); enabled: win.crop.width>0 && win.crop.height>0; onClicked: { preview.show();preview.raise();preview.requestActivate() } }
  }
 }
 Window {
  id: preview; objectName: "croppedPreview"; visible: false; width: 480; height: 320; minimumWidth: 180; minimumHeight: 140
  title: qsTr("Hummingbird — Cropped preview"); color: theme.background
  ColumnLayout {
   anchors.fill: parent; anchors.margins: 8; spacing: 8
   RowLayout {
    PlainLabel { Layout.fillWidth: true; text: cropPreview.live ? qsTr("LIVE — screen sharing") : qsTr("FROZEN — no live sharing") }
    ActionButton { text: qsTr("Freeze"); enabled: cropPreview.live; onClicked: cropPreview.freeze() }
   }
   Item {
    id: cropViewport; Layout.fillWidth: true; Layout.fillHeight: true; clip: true
    LayoutMirroring.enabled: false; LayoutMirroring.childrenInherit: true
    readonly property real factor: Math.min(width/Math.max(1,win.crop.width),height/Math.max(1,win.crop.height))
    Item {
     width: win.crop.width*cropViewport.factor; height: win.crop.height*cropViewport.factor; anchors.centerIn: parent; clip: true
     Image { source: cropPreview.cropSource; cache: false; smooth: false; x: -win.crop.x*cropViewport.factor; y: -win.crop.y*cropViewport.factor; width: cropPreview.imageWidth*cropViewport.factor; height: cropPreview.imageHeight*cropViewport.factor }
    }
   }
   ActionButton { text: qsTr("Stop and clear"); onClicked: { cropPreview.stop();preview.close() } }
  }
  onClosing: { if(cropPreview.live || cropPreview.starting)cropPreview.freeze() }
 }
 Dialog {
  id: help; anchors.centerIn: Overlay.overlay; width: Math.min(720,win.width-48); modal: true; focus: true
  title: qsTr("Using Hummingbird"); standardButtons: Dialog.Close
  background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
  contentItem: PlainLabel { text: qsTr("Start live sharing opens the desktop's source-selection dialog. Only sources offered there are available. Move this window away from the shared area to avoid a repeating mirror effect.\n\nDrag to crop using source-image pixel boundaries. A source-size change clears the crop so you can select it again. The preview can be resized; it does not forward keyboard or mouse input.\n\nFreeze stops screen sharing and retains the last frame. Stop and clear stops sharing and releases captured images. Closing the crop window freezes sharing; closing the editor stops and clears everything. Nothing is recorded or started automatically.\n\nLive capture is experimental on Wayland and requires Qt's FFmpeg backend, PipeWire and a working ScreenCast portal. Preview updates are limited to 10 per second and 32 million source pixels. A static source need not emit new frames. Capture image and Open image remain available without live sharing.\n\nCtrl+O: open image · Escape: close · F1: help") }
 }
 Shortcut { sequence: "Ctrl+O"; enabled: !win.busy && !cropPreview.live && !help.visible; onActivated: cropPicker.openFile() }
 Shortcut { sequence: "Escape"; enabled: !help.visible; onActivated: win.close() }
 Shortcut { sequence: "F1"; onActivated: help.open() }
}
