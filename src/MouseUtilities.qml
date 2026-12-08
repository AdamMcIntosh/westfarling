import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
ApplicationWindow {
 id: win; width: 1080; height: 780; minimumWidth: 780; minimumHeight: 580
 visible: true; title: qsTr("Jerboa — Mouse Utilities"); color: theme.background
 Material.theme: theme.light ? Material.Light : Material.Dark
 Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground; Material.roundedScale: theme.radius
 readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
 LayoutMirroring.enabled: rtl; LayoutMirroring.childrenInherit: true
 readonly property var bounds: mouseUtilities.desktopBounds
 Component.onCompleted: mouseUtilities.refresh()
 component PlainLabel: Label { textFormat: Text.PlainText; wrapMode: Text.WordWrap; color: theme.foreground }
 component ActionButton: Button {
  id: action; property bool highlightedBtn: false
  leftPadding: 11; rightPadding: 11; topPadding: 5; bottomPadding: 5
  background: Rectangle {
   implicitHeight: 34; radius: theme.radius
   color: action.highlightedBtn ? theme.accent : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, action.down ? 0.14 : (action.hovered && action.enabled ? 0.07 : 0))
   border.width: 1
   border.color: action.highlightedBtn ? theme.accent : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, action.enabled ? 0.32 : 0.14)
  }
  contentItem: Label {
   text: action.text; textFormat: Text.PlainText
   font.bold: action.highlightedBtn
   color: action.highlightedBtn ? theme.accentForeground : theme.foreground
   opacity: action.enabled ? 1 : 0.4
   horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
  }
 }
 ColumnLayout {
  anchors.fill: parent; anchors.margins: 20; spacing: 10
  RowLayout {
   PlainLabel { Layout.fillWidth: true; text: win.title; font.bold: true; font.pixelSize: 24 }
   ActionButton { objectName: "locatePointerButton"; text: qsTr("Locate pointer"); enabled: mouseUtilities.hyprlandReady && !mouseUtilities.busy; onClicked: mouseUtilities.locatePointer() }
   ActionButton { objectName: "resetZoomButton"; text: qsTr("Reset zoom"); enabled: mouseUtilities.hyprlandReady && !mouseUtilities.busy; onClicked: mouseUtilities.resetZoom() }
   ActionButton { objectName: "refreshMouseButton"; text: qsTr("Refresh"); enabled: !mouseUtilities.busy && !mouseUtilities.trial; onClicked: mouseUtilities.refresh() }
   ActionButton { objectName: "mouseHelpButton"; text: qsTr("Help"); onClicked: help.open() }
  }
  RowLayout {
   Layout.fillWidth: true; Layout.fillHeight: true; spacing: 12
   // Left pane: Mouse Jump multi-monitor overview & edge wrap
   Rectangle {
    Layout.fillWidth: true; Layout.fillHeight: true; radius: theme.radius
    color: theme.background; border.color: theme.foreground
    ColumnLayout {
     anchors.fill: parent; anchors.margins: 12; spacing: 8
     PlainLabel { font.bold: true; text: qsTr("Mouse Jump & Edge Wrap") }
     PlainLabel {
      Layout.fillWidth: true; font.pixelSize: 13; opacity: 0.82
      text: qsTr("Click anywhere on the monitor map to move the pointer, or jump to a monitor center or opposite desktop edge.")
     }
     Rectangle {
      id: mapFrame; objectName: "monitorMapFrame"; Layout.fillWidth: true; Layout.fillHeight: true; clip: true; radius: Math.min(4, theme.radius)
      color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.04)
      border.width: 1; border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.2)
      Item {
       id: mapCanvas; objectName: "monitorMapCanvas"; anchors.fill: parent; anchors.margins: 12
       LayoutMirroring.enabled: false; LayoutMirroring.childrenInherit: true
       readonly property real scaleFactor: Math.min(width / Math.max(1, win.bounds.width), height / Math.max(1, win.bounds.height))
       readonly property real offsetX: (width - win.bounds.width * scaleFactor) / 2
       readonly property real offsetY: (height - win.bounds.height * scaleFactor) / 2
       Repeater {
        model: mouseUtilities.monitors
        Rectangle {
         id: monBox
         required property var modelData
         x: mapCanvas.offsetX + (monBox.modelData.x - win.bounds.x) * mapCanvas.scaleFactor
         y: mapCanvas.offsetY + (monBox.modelData.y - win.bounds.y) * mapCanvas.scaleFactor
         width: Math.max(24, monBox.modelData.width * mapCanvas.scaleFactor)
         height: Math.max(18, monBox.modelData.height * mapCanvas.scaleFactor)
         radius: Math.min(4, theme.radius)
         color: monBox.modelData.name === mouseUtilities.cursorMonitor
          ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.2)
          : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08)
         border.width: monBox.modelData.name === mouseUtilities.cursorMonitor ? 2 : 1
         border.color: monBox.modelData.name === mouseUtilities.cursorMonitor ? theme.accent : theme.foreground
         Column {
          anchors.centerIn: parent; spacing: 2
          PlainLabel {
           anchors.horizontalCenter: parent.horizontalCenter; font.bold: true; font.pixelSize: 13
           text: monBox.modelData.name
          }
          PlainLabel {
           anchors.horizontalCenter: parent.horizontalCenter; font.pixelSize: 11; opacity: 0.75
           text: monBox.modelData.width + " × " + monBox.modelData.height
          }
         }
        }
       }
       Rectangle {
        id: pointerDot; objectName: "pointerDot"
        visible: mouseUtilities.hyprlandReady && mouseUtilities.monitors.length > 0
        width: 14; height: 14; radius: 7
        color: "#ef4444"; border.width: 2; border.color: "#ffffff"
        x: mapCanvas.offsetX + (mouseUtilities.cursorX - win.bounds.x) * mapCanvas.scaleFactor - 7
        y: mapCanvas.offsetY + (mouseUtilities.cursorY - win.bounds.y) * mapCanvas.scaleFactor - 7
       }
       MouseArea {
        objectName: "mapJumpArea"; anchors.fill: parent
        enabled: mouseUtilities.hyprlandReady && !mouseUtilities.busy && mouseUtilities.monitors.length > 0
        cursorShape: Qt.CrossCursor
        onClicked: function(mouse) {
         const lx = win.bounds.x + (mouse.x - mapCanvas.offsetX) / Math.max(0.0001, mapCanvas.scaleFactor)
         const ly = win.bounds.y + (mouse.y - mapCanvas.offsetY) / Math.max(0.0001, mapCanvas.scaleFactor)
         mouseUtilities.jumpTo(lx, ly)
        }
       }
      }
      PlainLabel {
       anchors.centerIn: parent; width: parent.width - 24; horizontalAlignment: Text.AlignHCenter
       visible: !mouseUtilities.hyprlandReady || mouseUtilities.monitors.length === 0
       text: qsTr("Start Jerboa inside an active Hyprland session to view monitors and jump the pointer.")
      }
     }
     Flow {
      Layout.fillWidth: true; spacing: 6
      Repeater {
       model: mouseUtilities.monitors
       ActionButton {
        id: monBtn
        required property var modelData
        required property int index
        objectName: "jumpMonitor_" + monBtn.index
        text: (monBtn.index + 1) + ": " + monBtn.modelData.name
        enabled: mouseUtilities.hyprlandReady && !mouseUtilities.busy
        onClicked: mouseUtilities.jumpToMonitor(monBtn.modelData.name)
       }
      }
      ActionButton { objectName: "wrapLeftButton"; text: qsTr("Wrap left → right"); enabled: mouseUtilities.hyprlandReady && !mouseUtilities.busy; onClicked: mouseUtilities.wrapEdge("left") }
      ActionButton { objectName: "wrapRightButton"; text: qsTr("Wrap right → left"); enabled: mouseUtilities.hyprlandReady && !mouseUtilities.busy; onClicked: mouseUtilities.wrapEdge("right") }
     }
    }
   }
   // Right pane: fixed width 460 px, holding Auto Hide Cursor & Capability Matrix
   Item {
    Layout.preferredWidth: 460; Layout.minimumWidth: 420; Layout.maximumWidth: 460; Layout.fillHeight: true
    ColumnLayout {
     anchors.fill: parent; spacing: 10
    Rectangle {
     Layout.fillWidth: true; implicitHeight: policyCol.implicitHeight + 24; radius: theme.radius
     color: theme.background; border.color: theme.foreground
     ColumnLayout {
      id: policyCol; anchors.fill: parent; anchors.margins: 12; spacing: 8
      PlainLabel { font.bold: true; text: qsTr("Auto Hide Cursor & Warp Policy") }
      RowLayout {
       Layout.fillWidth: true
       PlainLabel { Layout.fillWidth: true; Layout.preferredWidth: 1; text: qsTr("Auto-hide idle timeout (seconds, 0 = off)") }
       SpinBox {
        id: timeoutSpin; objectName: "inactiveTimeoutSpin"
        from: 0; to: 60; editable: true
        enabled: mouseUtilities.hyprlandReady && !mouseUtilities.trial && !mouseUtilities.busy
        value: mouseUtilities.settings.inactive_timeout !== undefined ? mouseUtilities.settings.inactive_timeout : 0
        onValueModified: mouseUtilities.setSetting("inactive_timeout", value)
       }
      }
      CheckBox {
       id: hideKeyBox; objectName: "hideOnKeyCheck"; Layout.fillWidth: true
       text: qsTr("Hide pointer while typing (restores on motion)")
       enabled: mouseUtilities.hyprlandReady && !mouseUtilities.trial && !mouseUtilities.busy
       checked: Boolean(mouseUtilities.settings.hide_on_key_press)
       contentItem: PlainLabel {
        text: hideKeyBox.text; opacity: hideKeyBox.enabled ? 1 : 0.45
        leftPadding: win.rtl ? 0 : hideKeyBox.indicator.width + hideKeyBox.spacing
        rightPadding: win.rtl ? hideKeyBox.indicator.width + hideKeyBox.spacing : 0
        verticalAlignment: Text.AlignVCenter
       }
       onToggled: mouseUtilities.setSetting("hide_on_key_press", checked)
      }
      CheckBox {
       id: noWarpsBox; objectName: "noWarpsCheck"; Layout.fillWidth: true
       text: qsTr("Disable automatic focus pointer warps (cursor:no_warps)")
       enabled: mouseUtilities.hyprlandReady && !mouseUtilities.trial && !mouseUtilities.busy
       checked: Boolean(mouseUtilities.settings.no_warps)
       contentItem: PlainLabel {
        text: noWarpsBox.text; opacity: noWarpsBox.enabled ? 1 : 0.45
        leftPadding: win.rtl ? 0 : noWarpsBox.indicator.width + noWarpsBox.spacing
        rightPadding: win.rtl ? noWarpsBox.indicator.width + noWarpsBox.spacing : 0
        verticalAlignment: Text.AlignVCenter
       }
       onToggled: mouseUtilities.setSetting("no_warps", checked)
      }
      RowLayout {
       Layout.fillWidth: true
       PlainLabel { Layout.fillWidth: true; Layout.preferredWidth: 1; text: qsTr("Workspace switch warp") }
       ComboBox {
        id: wsWarpCombo; objectName: "workspaceWarpCombo"; Layout.preferredWidth: 150; leftPadding: 0; rightPadding: 0
        Material.roundedScale: theme.radius
        enabled: mouseUtilities.hyprlandReady && !mouseUtilities.trial && !mouseUtilities.busy
        model: [qsTr("Off"), qsTr("Enabled"), qsTr("Force")]
        currentIndex: mouseUtilities.settings.warp_on_change_workspace !== undefined ? mouseUtilities.settings.warp_on_change_workspace : 1
        contentItem: PlainLabel { text: wsWarpCombo.displayText; leftPadding: win.rtl ? 36 : 12; rightPadding: win.rtl ? 12 : 36; verticalAlignment: Text.AlignVCenter; maximumLineCount: 1; elide: Text.ElideRight }
        onActivated: mouseUtilities.setSetting("warp_on_change_workspace", currentIndex)
       }
      }
      Flow {
       Layout.fillWidth: true; spacing: 8
       ActionButton {
        objectName: "testCursorButton"
        text: qsTr("Test 30 s")
        enabled: mouseUtilities.hyprlandReady && mouseUtilities.dirty && !mouseUtilities.trial && !mouseUtilities.busy
        onClicked: mouseUtilities.startTrial()
       }
       ActionButton {
        objectName: "keepCursorButton"
        highlightedBtn: mouseUtilities.trial
        text: qsTr("Keep")
        enabled: mouseUtilities.trial && !mouseUtilities.busy
        onClicked: mouseUtilities.keepSettings()
       }
       ActionButton {
        objectName: "revertCursorButton"
        text: qsTr("Revert")
        enabled: mouseUtilities.trial && !mouseUtilities.busy
        onClicked: mouseUtilities.revertTrial()
       }
       ActionButton {
        objectName: "restoreCursorButton"
        text: qsTr("Restore previous")
        enabled: mouseUtilities.canRestore && !mouseUtilities.trial && !mouseUtilities.busy
        onClicked: mouseUtilities.restorePrevious()
       }
      }
     }
    }
    Rectangle {
     Layout.fillWidth: true; Layout.fillHeight: true; radius: theme.radius
     color: theme.background; border.color: theme.foreground
     ColumnLayout {
      anchors.fill: parent; anchors.margins: 12; spacing: 6
      PlainLabel { font.bold: true; text: qsTr("Wayland & Hyprland Capability Checklist") }
      ListView {
       id: capList; objectName: "capabilityList"; Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 6
       model: mouseUtilities.capabilities
       ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
       delegate: Rectangle {
        id: capRow
        required property var modelData
        width: capList.width - 6; height: capCol.implicitHeight + 12; radius: Math.min(4, theme.radius)
        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.04)
        ColumnLayout {
         id: capCol; anchors.fill: parent; anchors.margins: 6; spacing: 2
         RowLayout {
          Layout.fillWidth: true
          PlainLabel { Layout.fillWidth: true; font.bold: true; font.pixelSize: 13; text: capRow.modelData.name }
          PlainLabel {
           font.pixelSize: 12; font.bold: true
           color: capRow.modelData.status === "supported" ? theme.accent : (capRow.modelData.status === "partial" ? theme.foreground : "#e06060")
           text: capRow.modelData.statusLabel
          }
         }
         PlainLabel { Layout.fillWidth: true; font.pixelSize: 12; opacity: 0.78; text: capRow.modelData.detail }
        }
       }
      }
     }
     }
    }
   }
  }
  RowLayout {
   BusyIndicator { visible: mouseUtilities.busy; running: visible; Layout.preferredWidth: 26; Layout.preferredHeight: 26 }
   PlainLabel { Layout.fillWidth: true; text: mouseUtilities.message }
  }
 }
 Dialog {
  id: help; anchors.centerIn: Overlay.overlay; width: Math.min(740, win.width - 48); modal: true; focus: true
  title: qsTr("Using Jerboa"); standardButtons: Dialog.Close
  background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
  contentItem: PlainLabel {
   LayoutMirroring.enabled: win.rtl; LayoutMirroring.childrenInherit: true
   text: qsTr("Jerboa provides Wayland-safe pointer utilities for Hyprland and audits all seven PowerToys Mouse Utilities subfeatures.\n\nMouse Jump shows your scaled/rotated monitor layout and current pointer location. Click anywhere on the map or choose a monitor button (keys 1–9) to warp the pointer immediately. Opposite-edge wrap buttons (and headless westfarthing mouse-jump --edge left|right|up|down) jump across multi-monitor edges.\n\nLocate pointer highlights the active monitor and briefly pulses Hyprland's cursor zoom, restoring your previous zoom factor automatically after 0.9 seconds. Reset zoom forces cursor zoom back to 1.0× at any time.\n\nAuto Hide Cursor and Warp Policy apply changes as a 30-second live trial first. Choose Keep to write a scoped, reversible JERBOA block in ~/.config/hypr/input.lua (preserving Wren keyboard rules and user settings). Restore previous reverts input.lua only if it has not been edited externally.\n\nGlobal cross-window click highlighting, pointer crosshairs, and held-button drag locks are restricted by Wayland's client input isolation and are listed explicitly rather than emulated unreliably.\n\n1–9: jump to monitor · Ctrl+L: locate pointer · Ctrl+0: reset zoom · Ctrl+R: refresh · Ctrl+W or Escape: close · F1: help")
  }
 }
 Shortcut { sequence: "1"; enabled: !help.visible && !timeoutSpin.activeFocus && mouseUtilities.monitors.length >= 1; onActivated: mouseUtilities.jumpToMonitor(mouseUtilities.monitors[0].name) }
 Shortcut { sequence: "2"; enabled: !help.visible && !timeoutSpin.activeFocus && mouseUtilities.monitors.length >= 2; onActivated: mouseUtilities.jumpToMonitor(mouseUtilities.monitors[1].name) }
 Shortcut { sequence: "3"; enabled: !help.visible && !timeoutSpin.activeFocus && mouseUtilities.monitors.length >= 3; onActivated: mouseUtilities.jumpToMonitor(mouseUtilities.monitors[2].name) }
 Shortcut { sequence: "4"; enabled: !help.visible && !timeoutSpin.activeFocus && mouseUtilities.monitors.length >= 4; onActivated: mouseUtilities.jumpToMonitor(mouseUtilities.monitors[3].name) }
 Shortcut { sequence: "Ctrl+L"; enabled: !help.visible && mouseUtilities.hyprlandReady; onActivated: mouseUtilities.locatePointer() }
 Shortcut { sequence: "Ctrl+0"; enabled: !help.visible && mouseUtilities.hyprlandReady; onActivated: mouseUtilities.resetZoom() }
 Shortcut { sequence: "Ctrl+R"; enabled: !help.visible && !mouseUtilities.busy && !mouseUtilities.trial; onActivated: mouseUtilities.refresh() }
 Shortcut { sequence: "Ctrl+W"; enabled: !help.visible; onActivated: win.close() }
 Shortcut { sequence: "Escape"; enabled: !help.visible; onActivated: win.close() }
 Shortcut { sequence: "F1"; onActivated: help.open() }
}
