import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
ApplicationWindow {
 id: win; width: 920; height: 680; minimumWidth: 680; minimumHeight: 500
 visible: true; title: qsTr("Raven — Text Extractor"); color: theme.background
 Material.theme: theme.light ? Material.Light : Material.Dark
 Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground; Material.roundedScale: theme.radius
 readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
 LayoutMirroring.enabled: rtl; LayoutMirroring.childrenInherit: true
 readonly property bool busy: textExtractor.busy || ocrCapture.busy
 Component.onCompleted: {
  if (textExtractor.installedLanguages.length === 0 && !textExtractor.busy)
   textExtractor.refreshLanguages()
  if (initialOcrFile.toString().length > 0)
   Qt.callLater(function() { textExtractor.extractFromUrl(initialOcrFile) })
 }
 component PlainLabel: Label { textFormat: Text.PlainText; wrapMode: Text.WordWrap; color: theme.foreground }
 component ActionButton: Button {
  id: action
  leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
  background: Rectangle {
   implicitHeight: 36; radius: theme.radius
   color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, action.down ? 0.14 : (action.hovered && action.enabled ? 0.07 : 0))
   border.width: 1
   border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, action.enabled ? 0.32 : 0.14)
  }
  contentItem: Label {
   text: action.text; textFormat: Text.PlainText; color: theme.foreground
   opacity: action.enabled ? 1 : 0.4
   horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
  }
 }
 onClosing: function(event) {
  if (win.busy) {
   event.accepted = false
   ocrCapture.cancel()
   textExtractor.cancel()
  }
 }
 ColumnLayout {
  anchors.fill: parent; anchors.margins: 20; spacing: 10
  RowLayout {
   PlainLabel { Layout.fillWidth: true; text: win.title; font.bold: true; font.pixelSize: 24 }
   ActionButton { objectName: "ocrHelpButton"; text: qsTr("Help"); onClicked: help.open() }
  }
  PlainLabel { Layout.fillWidth: true; text: qsTr("Extract text with Tesseract OCR into an editable buffer before copying, or run Omarchy's frozen region capture.") }
  Flow {
   Layout.fillWidth: true; spacing: 8
   ActionButton { objectName: "captureOcrButton"; text: qsTr("Capture screenshot"); enabled: !win.busy && textExtractor.ocrReady; onClicked: ocrCapture.capture() }
   ActionButton { objectName: "openOcrImageButton"; text: qsTr("Open image"); enabled: !win.busy && textExtractor.ocrReady; onClicked: ocrPicker.openFile() }
   ActionButton { objectName: "quickRegionButton"; text: qsTr("Quick region to clipboard"); enabled: !win.busy; onClicked: textExtractor.launchDesktopCapture() }
   ActionButton { objectName: "refreshOcrLangsButton"; text: qsTr("Check OCR languages"); enabled: !win.busy; onClicked: textExtractor.refreshLanguages() }
   RowLayout {
    spacing: 6
    PlainLabel { text: qsTr("OCR language") }
    ComboBox {
     id: langCombo; objectName: "ocrLangCombo"; Layout.preferredWidth: 150; leftPadding: 0; rightPadding: 0
     Material.roundedScale: theme.radius
     enabled: !win.busy && textExtractor.installedLanguages.length > 0
     model: {
      var list = textExtractor.installedLanguages.slice()
      if (textExtractor.language.length > 0 && list.indexOf(textExtractor.language) < 0)
       list.unshift(textExtractor.language)
      return list
     }
     currentIndex: Math.max(0, model.indexOf(textExtractor.language))
     contentItem: PlainLabel { text: langCombo.displayText; leftPadding: win.rtl ? 36 : 12; rightPadding: win.rtl ? 12 : 36; verticalAlignment: Text.AlignVCenter; maximumLineCount: 1; elide: Text.ElideRight }
     onActivated: textExtractor.language = currentText
    }
   }
  }
  PlainLabel {
   Layout.fillWidth: true
   color: textExtractor.ocrReady ? theme.foreground : "#e06060"
   text: textExtractor.installedLanguages.length === 0
    ? qsTr("Installed Tesseract languages: none detected")
    : qsTr("Installed Tesseract languages: %1").arg(textExtractor.installedLanguages.join(", "))
  }
  Rectangle {
   Layout.fillWidth: true; Layout.fillHeight: true; color: theme.background; border.color: theme.foreground; radius: theme.radius
   ScrollView {
    anchors.fill: parent; anchors.margins: 4
    TextArea {
     id: editor; objectName: "ocrEditor"
     text: textExtractor.text
     placeholderText: qsTr("Recognized text appears here so you can review or edit it before copying.")
     wrapMode: TextEdit.Wrap; selectByMouse: true
     color: theme.foreground; font.pixelSize: 15
     background: null
     onTextEdited: textExtractor.text = text
    }
   }
  }
  PlainLabel { Layout.fillWidth: true; Layout.minimumHeight: font.pixelSize * 2; text: textExtractor.message }
  RowLayout {
   BusyIndicator { visible: win.busy; running: visible; Layout.preferredWidth: 28; Layout.preferredHeight: 28 }
   ActionButton { visible: win.busy; text: qsTr("Cancel"); onClicked: { ocrCapture.cancel(); textExtractor.cancel() } }
   PlainLabel { visible: textExtractor.sourceLabel.length > 0; text: qsTr("Source: %1").arg(textExtractor.sourceLabel) }
   Item { Layout.fillWidth: true }
   ActionButton { objectName: "clearOcrButton"; text: qsTr("Clear text"); enabled: textExtractor.text.length > 0 && !win.busy; onClicked: textExtractor.clearText() }
   ActionButton { objectName: "copyOcrButton"; text: qsTr("Copy text"); enabled: textExtractor.text.length > 0 && !win.busy; onClicked: textExtractor.copyText() }
  }
 }
 Dialog {
  id: help; anchors.centerIn: Overlay.overlay; width: Math.min(700, win.width - 48); modal: true; focus: true
  title: qsTr("Using Raven"); standardButtons: Dialog.Close
  background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
  contentItem: PlainLabel {
   LayoutMirroring.enabled: win.rtl; LayoutMirroring.childrenInherit: true
   text: qsTr("Raven checks installed Tesseract language packs (following OMARCHY_OCR_LANGS, default eng) and reports missing language data explicitly.\n\nCapture screenshot uses the desktop screenshot portal and runs Tesseract off the UI thread into the editable field without overwriting your clipboard. Open image extracts text from a local static PNG, JPEG or BMP file (up to 32 MiB and 32 million pixels). Edit the recognized text as needed, then choose Copy text.\n\nQuick region to clipboard launches Omarchy's native frozen-screen region selector (omarchy capture text), which copies directly to the Wayland clipboard when text is recognized.\n\nCtrl+O: open image · Ctrl+Shift+C: copy full text · Ctrl+W or Escape: close · F1: help")
  }
 }
 Shortcut { sequence: "Ctrl+O"; enabled: !win.busy && textExtractor.ocrReady && !help.visible; onActivated: ocrPicker.openFile() }
 Shortcut { sequence: "Ctrl+Shift+C"; enabled: textExtractor.text.length > 0 && !win.busy && !help.visible; onActivated: textExtractor.copyText() }
 Shortcut { sequence: "Ctrl+W"; enabled: !help.visible; onActivated: win.close() }
 Shortcut { sequence: "Escape"; enabled: !help.visible && !editor.activeFocus; onActivated: win.close() }
 Shortcut { sequence: "F1"; onActivated: help.open() }
}
