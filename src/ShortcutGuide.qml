import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
ApplicationWindow {
 id: win; width: 1020; height: 740; minimumWidth: 740; minimumHeight: 540
 visible: true; title: qsTr("Meerkat — Shortcut Guide"); color: theme.background
 Material.theme: theme.light ? Material.Light : Material.Dark
 Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground; Material.roundedScale: theme.radius
 readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
 LayoutMirroring.enabled: rtl; LayoutMirroring.childrenInherit: true
 Component.onCompleted: shortcutGuide.refresh()
 component PlainLabel: Label { textFormat: Text.PlainText; wrapMode: Text.WordWrap; color: theme.foreground }
 component ActionButton: Button {
  id: action; property bool activeFilter: false
  leftPadding: 12; rightPadding: 12; topPadding: 6; bottomPadding: 6
  background: Rectangle {
   implicitHeight: 36; radius: theme.radius
   color: action.activeFilter ? theme.accent : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, action.down ? 0.14 : (action.hovered && action.enabled ? 0.07 : 0))
   border.width: 1
   border.color: action.activeFilter ? theme.accent : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, action.enabled ? 0.32 : 0.14)
  }
  contentItem: Label {
   text: action.text; textFormat: Text.PlainText
   font.bold: action.activeFilter
   color: action.activeFilter ? theme.accentForeground : theme.foreground
   opacity: action.enabled ? 1 : 0.4
   horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
  }
 }
 ColumnLayout {
  anchors.fill: parent; anchors.margins: 20; spacing: 10
  RowLayout {
   PlainLabel { Layout.fillWidth: true; text: win.title; font.bold: true; font.pixelSize: 24 }
   ActionButton { objectName: "openOmarchyBindingsButton"; text: qsTr("Open Omarchy bindings menu"); enabled: shortcutGuide.canLaunchMenu; onClicked: shortcutGuide.openOmarchyMenu() }
   ActionButton { objectName: "refreshShortcutsButton"; text: qsTr("Refresh"); enabled: !shortcutGuide.busy; onClicked: shortcutGuide.refresh() }
   ActionButton { objectName: "shortcutsHelpButton"; text: qsTr("Help"); onClicked: help.open() }
  }
  Rectangle {
   Layout.fillWidth: true; implicitHeight: summaryCol.implicitHeight + 20; radius: theme.radius
   color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05)
   border.width: 1; border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.25)
   ColumnLayout {
    id: summaryCol; anchors.fill: parent; anchors.margins: 10; spacing: 4
    PlainLabel { font.bold: true; text: qsTr("Configured Grab & Move and Desktop Zoom") }
    PlainLabel { objectName: "moveDragLabel"; Layout.fillWidth: true; text: qsTr("Move window drag: %1").arg(shortcutGuide.moveSummary) }
    PlainLabel { objectName: "resizeDragLabel"; Layout.fillWidth: true; text: qsTr("Resize window drag: %1").arg(shortcutGuide.resizeSummary) }
    PlainLabel { objectName: "zoomSummaryLabel"; Layout.fillWidth: true; text: qsTr("Compositor zoom: %1").arg(shortcutGuide.zoomSummary) }
   }
  }
  RowLayout {
   Layout.fillWidth: true; spacing: 8
   TextField {
    id: searchField; objectName: "shortcutSearchField"; Layout.fillWidth: true
    Material.roundedScale: theme.radius
    placeholderText: qsTr("Search keys, actions, or application names")
    text: shortcutGuide.query
    onTextEdited: shortcutGuide.query = text
   }
   ActionButton { objectName: "filter_all"; text: qsTr("All"); activeFilter: shortcutGuide.sourceFilter === "all"; onClicked: shortcutGuide.sourceFilter = "all" }
   ActionButton { objectName: "filter_desktop"; text: qsTr("Desktop"); activeFilter: shortcutGuide.sourceFilter === "desktop"; onClicked: shortcutGuide.sourceFilter = "desktop" }
   ActionButton { objectName: "filter_westfarthing"; text: qsTr("Westfarthing"); activeFilter: shortcutGuide.sourceFilter === "westfarthing"; onClicked: shortcutGuide.sourceFilter = "westfarthing" }
   ActionButton { objectName: "filter_manifests"; text: qsTr("App manifests"); activeFilter: shortcutGuide.sourceFilter === "manifests"; onClicked: shortcutGuide.sourceFilter = "manifests" }
  }
  Rectangle {
   Layout.fillWidth: true; Layout.fillHeight: true; color: theme.background; border.color: theme.foreground; radius: theme.radius
   ListView {
    id: list; objectName: "shortcutList"; anchors.fill: parent; anchors.margins: 4; clip: true; spacing: 4
    model: shortcutGuide.entries
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
    delegate: Rectangle {
     required property var modelData
     width: list.width - 8; height: Math.max(44, rowLayout.implicitHeight + 12); radius: Math.min(4, theme.radius)
     color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.04)
     RowLayout {
      id: rowLayout; anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10; spacing: 12
      PlainLabel { Layout.preferredWidth: 230; font.bold: true; text: modelData.keys || "" }
      PlainLabel { Layout.fillWidth: true; text: modelData.action || "" }
      PlainLabel { Layout.preferredWidth: 160; opacity: 0.72; horizontalAlignment: Text.AlignRight; text: modelData.group || "" }
     }
    }
   }
   PlainLabel {
    anchors.centerIn: parent; width: parent.width - 32; horizontalAlignment: Text.AlignHCenter
    visible: shortcutGuide.entries.length === 0 && !shortcutGuide.busy
    text: qsTr("No shortcuts matched the current search and filter.")
   }
  }
  RowLayout {
   BusyIndicator { visible: shortcutGuide.busy; running: visible; Layout.preferredWidth: 26; Layout.preferredHeight: 26 }
   PlainLabel { Layout.fillWidth: true; text: shortcutGuide.message }
   PlainLabel { text: qsTr("Entries: %1").arg(shortcutGuide.entries.length) }
  }
 }
 Dialog {
  id: help; anchors.centerIn: Overlay.overlay; width: Math.min(720, win.width - 48); modal: true; focus: true
  title: qsTr("Using Meerkat"); standardButtons: Dialog.Close
  background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
  contentItem: PlainLabel {
   LayoutMirroring.enabled: win.rtl; LayoutMirroring.childrenInherit: true
   text: qsTr("Meerkat inspects your live Hyprland bindings (including mouse drag move/resize bindings and compositor zoom), lists Westfarthing commands, and loads optional per-application JSON shortcut manifests from ~/.config/westfarthing/shortcuts/*.json.\n\nEach manifest file uses {\"app\": \"App Name\", \"shortcuts\": [{\"keys\": \"Ctrl+K\", \"action\": \"Open palette\"}]} (up to 64 files, 128 KiB each). Meerkat is read-only and never modifies your Hyprland bindings.\n\nChoose Open Omarchy bindings menu at any time to launch Omarchy's interactive keybinding launcher.\n\nCtrl+F: focus search · Ctrl+R: refresh · Ctrl+W or Escape: close · F1: help")
  }
 }
 Shortcut { sequence: "Ctrl+F"; enabled: !help.visible; onActivated: searchField.forceActiveFocus() }
 Shortcut { sequence: "Ctrl+R"; enabled: !shortcutGuide.busy && !help.visible; onActivated: shortcutGuide.refresh() }
 Shortcut { sequence: "Ctrl+W"; enabled: !help.visible; onActivated: win.close() }
 Shortcut { sequence: "Escape"; enabled: !help.visible; onActivated: { if (searchField.activeFocus && searchField.text.length > 0) { searchField.text = ""; shortcutGuide.query = "" } else win.close() } }
 Shortcut { sequence: "F1"; onActivated: help.open() }
}
