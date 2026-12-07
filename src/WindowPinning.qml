import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win; width: 820; height: 540; minimumWidth: 640; minimumHeight: 460
    visible: true; title: qsTr("Porcupine — Window Pinning"); color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent; Material.foreground: theme.foreground; Material.background: theme.background; Material.roundedScale: theme.radius
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.enabled: rtl; LayoutMirroring.childrenInherit: true
    onClosing: function(event) { if (windowPinning.busy) event.accepted = false }
    component PlainLabel: Label { color: theme.foreground; textFormat: Text.PlainText; wrapMode: Text.WordWrap }
    component ActionButton: Button { id: action; contentItem: Label { text: action.text; textFormat: Text.PlainText; color: theme.foreground; opacity: action.enabled ? 1 : 0.4; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter } }
    component PanelDialog: Dialog {
        id: panel; anchors.centerIn: Overlay.overlay; width: Math.min(720, win.width - 48); modal: true; focus: true
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
        footer: DialogButtonBox { standardButtons: panel.standardButtons; onAccepted: panel.accept(); onRejected: panel.reject(); LayoutMirroring.enabled: win.rtl; LayoutMirroring.childrenInherit: true }
    }
    function reviewPin(pin) { if (picker.currentIndex >= 0 && !windowPinning.busy) windowPinning.preview(picker.currentValue, pin) }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 24; spacing: 16
        RowLayout {
            PlainLabel { Layout.fillWidth: true; text: win.title; font.bold: true; font.pixelSize: 24 }
            ActionButton { text: qsTr("Refresh"); enabled: !windowPinning.busy; onClicked: windowPinning.refresh() }
            ActionButton { text: qsTr("Help"); onClicked: help.open() }
        }
        PlainLabel { Layout.fillWidth: true; text: qsTr("Pinned windows float and stay visible across workspaces on their monitor. This is different from keeping a window on top only within one workspace.") }
        ComboBox { id: picker; objectName: "pinWindowPicker"; Layout.fillWidth: true; model: windowPinning.windows; textRole: "label"; valueRole: "address"; enabled: !windowPinning.busy }
        PlainLabel { Layout.fillWidth: true; visible: picker.count === 0 && !windowPinning.busy; text: qsTr("No supported windows. Refresh after opening a normal application window.") }
        PlainLabel { Layout.fillWidth: true; text: qsTr("Each confirmed change saves one previous window state. Restore returns that window's pin state and floating geometry, or lets the compositor retile it.") }
        ScrollView { Layout.fillWidth: true; Layout.fillHeight: true; clip: true; contentWidth: availableWidth
            TextArea { text: windowPinning.message; readOnly: true; textFormat: TextEdit.PlainText; wrapMode: TextEdit.Wrap; color: theme.foreground; background: null }
        }
        RowLayout {
            BusyIndicator { visible: running; running: windowPinning.busy; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
            ActionButton { text: qsTr("Cancel operation"); visible: windowPinning.busy; onClicked: windowPinning.cancel() }
            Item { Layout.fillWidth: true }
            ActionButton { text: qsTr("Review restore"); enabled: !windowPinning.busy && windowPinning.canRestore; onClicked: windowPinning.previewRestore() }
            ActionButton { text: qsTr("Review unpin"); enabled: !windowPinning.busy && picker.currentIndex >= 0; onClicked: win.reviewPin(false) }
            ActionButton { text: qsTr("Review pin"); enabled: !windowPinning.busy && picker.currentIndex >= 0; onClicked: win.reviewPin(true) }
        }
    }
    Connections { target: windowPinning; function onReviewReady() { confirmation.open() } }
    PanelDialog { id: confirmation; objectName: "pinConfirmation"; title: qsTr("Review pinning changes"); standardButtons: Dialog.Ok | Dialog.Cancel; contentItem: PlainLabel { text: windowPinning.review; LayoutMirroring.enabled: win.rtl } onAccepted: windowPinning.apply() }
    PanelDialog { id: help; title: qsTr("Porcupine shortcuts"); standardButtons: Dialog.Close; contentItem: PlainLabel { LayoutMirroring.enabled: win.rtl; text: qsTr("Ctrl+P: review pin\nCtrl+U: review unpin\nCtrl+R: refresh windows\nCtrl+Z: review previous-state restore\nCtrl+W / Escape: close\nF1: help\n\nPinning makes a window floating and visible across workspaces. Unpinning leaves it floating on the current workspace. Restore is limited to the same window and compositor session, with unchanged monitor geometry. Fullscreen, grouped and special-workspace windows are excluded. No persistent compositor rules or shortcuts are installed.") } }
    Shortcut { sequence: "Ctrl+P"; onActivated: win.reviewPin(true) }
    Shortcut { sequence: "Ctrl+U"; onActivated: win.reviewPin(false) }
    Shortcut { sequence: "Ctrl+Z"; enabled: !windowPinning.busy; onActivated: windowPinning.previewRestore() }
    Shortcut { sequence: "Ctrl+R"; enabled: !windowPinning.busy; onActivated: windowPinning.refresh() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Escape"; enabled: !confirmation.visible && !help.visible; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Component.onCompleted: windowPinning.refresh()
}
