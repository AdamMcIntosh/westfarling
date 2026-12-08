import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
ApplicationWindow {
 id: win; width: 920; height: 660; minimumWidth: 680; minimumHeight: 480
 visible: true; title: qsTr("Magpie — Command Palette"); color: theme.background
 Material.theme: theme.light ? Material.Light : Material.Dark
 Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground; Material.roundedScale: theme.radius
 readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
 LayoutMirroring.enabled: rtl; LayoutMirroring.childrenInherit: true
 Component.onCompleted: {
  commandPalette.refresh()
  searchInput.forceActiveFocus()
 }
 component PlainLabel: Label { textFormat: Text.PlainText; wrapMode: Text.WordWrap; color: theme.foreground }
 component ActionButton: Button {
  id: action; property bool activeChip: false
  leftPadding: 10; rightPadding: 10; topPadding: 5; bottomPadding: 5
  background: Rectangle {
   implicitHeight: 34; radius: theme.radius
   color: action.activeChip ? theme.accent : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, action.down ? 0.14 : (action.hovered && action.enabled ? 0.07 : 0))
   border.width: 1
   border.color: action.activeChip ? theme.accent : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, action.enabled ? 0.32 : 0.14)
  }
  contentItem: Label {
   text: action.text; textFormat: Text.PlainText
   font.bold: action.activeChip
   color: action.activeChip ? theme.accentForeground : theme.foreground
   opacity: action.enabled ? 1 : 0.4
   horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
  }
 }
 ColumnLayout {
  anchors.fill: parent; anchors.margins: 20; spacing: 10
  RowLayout {
   PlainLabel { Layout.fillWidth: true; text: win.title; font.bold: true; font.pixelSize: 24 }
   ActionButton { objectName: "paletteHelpButton"; text: qsTr("Help"); onClicked: help.open() }
  }
  Rectangle {
   Layout.fillWidth: true; implicitHeight: 44; radius: theme.radius; color: theme.background
   border.width: searchInput.activeFocus ? 2 : 1
   border.color: searchInput.activeFocus ? theme.accent : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.35)
   PlainLabel {
    anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
    verticalAlignment: Text.AlignVCenter; maximumLineCount: 1; elide: Text.ElideRight
    opacity: 0.55; visible: searchInput.text.length === 0
    text: qsTr("Search Westfarthing tools, actions, = math (e.g. = 1920*1080), or #HEX colors")
   }
   TextInput {
    id: searchInput; objectName: "paletteSearchField"
    anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
    verticalAlignment: TextInput.AlignVCenter; clip: true; selectByMouse: true
    color: theme.foreground; font.pixelSize: 15
    text: commandPalette.query
    onTextEdited: commandPalette.query = text
    Keys.onDownPressed: function(event) { commandPalette.moveSelection(1); list.positionViewAtIndex(commandPalette.selectedIndex, ListView.Contain); event.accepted = true }
    Keys.onUpPressed: function(event) { commandPalette.moveSelection(-1); list.positionViewAtIndex(commandPalette.selectedIndex, ListView.Contain); event.accepted = true }
    Keys.onReturnPressed: function(event) { commandPalette.activateSelected(); event.accepted = true }
    Keys.onEnterPressed: function(event) { commandPalette.activateSelected(); event.accepted = true }
   }
  }
  Flow {
   Layout.fillWidth: true; spacing: 6
   ActionButton { objectName: "cat_all"; text: qsTr("All"); activeChip: commandPalette.categoryFilter === "all"; onClicked: commandPalette.categoryFilter = "all" }
   ActionButton { objectName: "cat_clipboard"; text: qsTr("Clipboard & Text"); activeChip: commandPalette.categoryFilter === "clipboard-text"; onClicked: commandPalette.categoryFilter = "clipboard-text" }
   ActionButton { objectName: "cat_files"; text: qsTr("Files"); activeChip: commandPalette.categoryFilter === "files"; onClicked: commandPalette.categoryFilter = "files" }
   ActionButton { objectName: "cat_windows"; text: qsTr("Windows"); activeChip: commandPalette.categoryFilter === "windows"; onClicked: commandPalette.categoryFilter = "windows" }
   ActionButton { objectName: "cat_input"; text: qsTr("Input"); activeChip: commandPalette.categoryFilter === "input"; onClicked: commandPalette.categoryFilter = "input" }
   ActionButton { objectName: "cat_displays"; text: qsTr("Displays"); activeChip: commandPalette.categoryFilter === "displays"; onClicked: commandPalette.categoryFilter = "displays" }
   ActionButton { objectName: "cat_system"; text: qsTr("System & Settings"); activeChip: commandPalette.categoryFilter === "system-settings"; onClicked: commandPalette.categoryFilter = "system-settings" }
  }
  Rectangle {
   Layout.fillWidth: true; Layout.fillHeight: true; color: theme.background; border.color: theme.foreground; radius: theme.radius
   ListView {
    id: list; objectName: "paletteList"; anchors.fill: parent; anchors.margins: 4; clip: true; spacing: 4
    model: commandPalette.results
    currentIndex: commandPalette.selectedIndex
    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
    delegate: Rectangle {
     id: rowCard
     required property var modelData
     required property int index
     readonly property bool selected: rowCard.index === commandPalette.selectedIndex
     width: list.width - 8; height: Math.max(54, rowCols.implicitHeight + 14); radius: Math.min(4, theme.radius)
     color: rowCard.selected ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18) : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.04)
     border.width: rowCard.selected ? 2 : 0
     border.color: theme.accent
     MouseArea {
      anchors.fill: parent
      onClicked: commandPalette.selectedIndex = rowCard.index
      onDoubleClicked: { commandPalette.selectedIndex = rowCard.index; commandPalette.activateSelected() }
     }
     RowLayout {
      id: rowCols; anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12; spacing: 10
      ColumnLayout {
       Layout.fillWidth: true; spacing: 2
       PlainLabel {
        Layout.fillWidth: true; font.bold: true
        text: (rowCard.modelData.favorite ? "★ " : "") + (rowCard.modelData.title || "")
       }
       PlainLabel {
        Layout.fillWidth: true; opacity: 0.78; font.pixelSize: 13
        text: rowCard.modelData.summary || ""
       }
      }
      PlainLabel {
       opacity: 0.72; font.pixelSize: 12
       text: rowCard.modelData.categoryName || ""
      }
      PlainLabel {
       font.pixelSize: 12
       color: rowCard.modelData.ready ? theme.foreground : (rowCard.modelData.executablesAvailable ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.65) : "#e06060")
       text: rowCard.modelData.ready ? qsTr("Ready") : (rowCard.modelData.executablesAvailable ? qsTr("Limited") : qsTr("Unavailable"))
      }
     }
    }
   }
   PlainLabel {
    anchors.centerIn: parent; width: parent.width - 32; horizontalAlignment: Text.AlignHCenter
    visible: commandPalette.results.length === 0
    text: qsTr("No commands matched your search.")
   }
  }
  PlainLabel { Layout.fillWidth: true; visible: commandPalette.message.length > 0; text: commandPalette.message }
  RowLayout {
   PlainLabel { text: qsTr("Commands: %1").arg(commandPalette.results.length) }
   Item { Layout.fillWidth: true }
   ActionButton {
    objectName: "favoriteCommandButton"
    text: qsTr("Toggle favorite")
    enabled: commandPalette.results.length > 0 && !(commandPalette.results[commandPalette.selectedIndex].id || "").startsWith("instant:")
    onClicked: commandPalette.toggleFavoriteSelected()
   }
   ActionButton {
    objectName: "runCommandButton"
    text: qsTr("Run selected")
    enabled: commandPalette.results.length > 0
    onClicked: commandPalette.activateSelected()
   }
  }
 }
 Dialog {
  id: help; anchors.centerIn: Overlay.overlay; width: Math.min(720, win.width - 48); modal: true; focus: true
  title: qsTr("Using Magpie"); standardButtons: Dialog.Close
  background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
  contentItem: PlainLabel {
   LayoutMirroring.enabled: win.rtl; LayoutMirroring.childrenInherit: true
   text: qsTr("Magpie searches Westfarthing's shared action registry — every tool workspace, direct cycle/OCR/picker/theme action, and integrated entry points for Omarchy's menu, app drawer (Firefly), and keybinding overlay.\n\nType an arithmetic expression (for example = 1920 * 1080 or 256 / 8) to evaluate and copy the result, or a 6-digit HEX color (for example #38bdf8) to inspect RGB/HSL and copy normalized HEX.\n\nPin frequently used commands with Ctrl+D; recent and favorite actions appear first when the search field is empty. Launching or closing commands leaves Owl's keep-awake session untouched.\n\nUp / Down: select · Enter: run or copy · Ctrl+D: toggle favorite · Ctrl+F: focus search · Ctrl+W or Escape: clear search or close · F1: help")
  }
 }
 Shortcut { sequence: "Ctrl+F"; enabled: !help.visible; onActivated: searchInput.forceActiveFocus() }
 Shortcut { sequence: "Ctrl+D"; enabled: !help.visible && commandPalette.results.length > 0; onActivated: commandPalette.toggleFavoriteSelected() }
 Shortcut { sequence: "Ctrl+R"; enabled: !help.visible; onActivated: commandPalette.refresh() }
 Shortcut { sequence: "Ctrl+W"; enabled: !help.visible; onActivated: win.close() }
 Shortcut { sequence: "Escape"; enabled: !help.visible; onActivated: { if (searchInput.text.length > 0) { searchInput.text = ""; commandPalette.query = "" } else win.close() } }
 Shortcut { sequence: "F1"; onActivated: help.open() }
}
