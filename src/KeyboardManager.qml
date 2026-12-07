import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
ApplicationWindow {
    id: win; width: 900; height: 740; minimumWidth: 720; minimumHeight: 600
    visible: true; title: qsTr("Wren — Keyboard Manager"); color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground; Material.roundedScale: theme.radius
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.enabled: rtl; LayoutMirroring.childrenInherit: true
    property bool allowClose: false
    property string pendingAction: ""
    property string pendingFile: ""
    onClosing: function(event) { if (keyboardManager.busy || keyboardManager.trial) { event.accepted = false; if (!keyboardManager.busy) keyboardManager.revert() } else if (keyboardManager.dirty && !allowClose) { event.accepted = false; pendingAction = "close"; discard.open() } }
    function readCurrent() { if (keyboardManager.dirty) { pendingAction = "refresh"; discard.open() } else keyboardManager.refresh() }
    function loadProfile() { pendingFile = profiles.currentValue; if (keyboardManager.dirty) { pendingAction = "load"; discard.open() } else keyboardManager.load(pendingFile) }
    component PlainLabel: Label { color: theme.foreground; textFormat: Text.PlainText; wrapMode: Text.WordWrap }
    component ActionButton: Button { id: action; contentItem: Label { text: action.text; textFormat: Text.PlainText; color: theme.foreground; opacity: action.enabled ? 1 : 0.4; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter } }
    component PanelDialog: Dialog {
        id: panel; anchors.centerIn: Overlay.overlay; width: Math.min(780, win.width - 48); modal: true; focus: true
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
        footer: DialogButtonBox { standardButtons: panel.standardButtons; onAccepted: panel.accept(); onRejected: panel.reject(); LayoutMirroring.enabled: win.rtl; LayoutMirroring.childrenInherit: true }
    }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 24; spacing: 12
        RowLayout {
            PlainLabel { Layout.fillWidth: true; text: win.title; font.pixelSize: 24; font.bold: true }
            ActionButton { text: qsTr("Read current settings"); enabled: !keyboardManager.busy && !keyboardManager.trial; onClicked: win.readCurrent() }
            ActionButton { text: qsTr("Help"); onClicked: help.open() }
        }
        PlainLabel { Layout.fillWidth: true; text: qsTr("Edit desktop XKB settings. Test for 30 seconds before saving. Device-specific overrides can take precedence.") }
        RowLayout {
            enabled: !keyboardManager.busy && !keyboardManager.trial
            ComboBox { id: profiles; Layout.fillWidth: true; model: keyboardManager.profiles; textRole: "name"; valueRole: "file" }
            ActionButton { text: qsTr("Load profile"); enabled: profiles.currentIndex >= 0; onClicked: win.loadProfile() }
            TextField { id: profileName; Layout.fillWidth: true; placeholderText: qsTr("Profile name"); maximumLength: 80 }
            ActionButton { text: qsTr("Save new copy"); onClicked: keyboardManager.save(profileName.text) }
        }
        ScrollView {
            Layout.fillWidth: true; Layout.fillHeight: true; clip: true; contentWidth: availableWidth; topPadding: 8; bottomPadding: 8
            ColumnLayout {
                width: parent.width; spacing: 12
                GridLayout {
                    columns: 2; Layout.fillWidth: true; enabled: !keyboardManager.busy && !keyboardManager.trial
                    TextField { objectName: "keyboardLayouts"; Layout.fillWidth: true; placeholderText: qsTr("Layouts (for example us,dk)"); text: keyboardManager.settings.kb_layout || ""; onTextEdited: keyboardManager.set("kb_layout", text) }
                    TextField { Layout.fillWidth: true; placeholderText: qsTr("Variants (comma-separated)"); text: keyboardManager.settings.kb_variant || ""; onTextEdited: keyboardManager.set("kb_variant", text) }
                    TextField { Layout.fillWidth: true; Layout.columnSpan: 2; placeholderText: qsTr("XKB options (comma-separated)"); text: keyboardManager.settings.kb_options || ""; onTextEdited: keyboardManager.set("kb_options", text) }
                    TextField { Layout.fillWidth: true; placeholderText: qsTr("Keyboard model (empty uses default)"); text: keyboardManager.settings.kb_model || ""; onTextEdited: keyboardManager.set("kb_model", text) }
                    TextField { Layout.fillWidth: true; placeholderText: qsTr("Rules (empty uses default)"); text: keyboardManager.settings.kb_rules || ""; onTextEdited: keyboardManager.set("kb_rules", text) }
                    PlainLabel { text: qsTr("Caps Lock preset") }
                    ComboBox { Layout.fillWidth: true; model: [qsTr("Choose a preset"), qsTr("Normal Caps Lock"), qsTr("Caps Lock as Escape"), qsTr("Caps Lock as Ctrl"), qsTr("Swap Caps Lock and Ctrl")]; onActivated: { keyboardManager.capsMode(currentIndex); currentIndex = 0 } }
                    PlainLabel { text: qsTr("Repeat rate (per second)") }
                    SpinBox { from: 1; to: 100; editable: true; value: keyboardManager.settings.repeat_rate || 40; onValueModified: keyboardManager.set("repeat_rate", value) }
                    PlainLabel { text: qsTr("Repeat delay (milliseconds)") }
                    SpinBox { from: 100; to: 2000; stepSize: 50; editable: true; value: keyboardManager.settings.repeat_delay || 250; onValueModified: keyboardManager.set("repeat_delay", value) }
                }
                PlainLabel { Layout.fillWidth: true; text: qsTr("Caps Lock presets replace Caps Lock options, including Omarchy's Shift+Caps Compose behavior. Other XKB options are preserved.") }
            }
        }
        TextField { objectName: "keyboardTestField"; Layout.fillWidth: true; placeholderText: qsTr("Type here to test the keyboard"); selectByMouse: true }
        PlainLabel { Layout.fillWidth: true; text: keyboardManager.message; visible: text.length > 0 }
        RowLayout {
            BusyIndicator { running: keyboardManager.busy; visible: running; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
            Item { Layout.fillWidth: true }
            ActionButton { text: qsTr("Review restore"); visible: !keyboardManager.trial; enabled: !keyboardManager.busy && keyboardManager.canRestore; onClicked: keyboardManager.previewRestore() }
            ActionButton { text: qsTr("Review keyboard test"); visible: !keyboardManager.trial; enabled: !keyboardManager.busy; onClicked: keyboardManager.preview() }
            ActionButton { text: qsTr("Revert"); visible: keyboardManager.trial; enabled: !keyboardManager.busy; onClicked: keyboardManager.revert() }
            ActionButton { text: qsTr("Keep"); visible: keyboardManager.trial; enabled: !keyboardManager.busy; onClicked: keyboardManager.keep() }
        }
    }
    Connections { target: keyboardManager; function onReviewReady() { confirmation.open() } }
    PanelDialog { id: confirmation; objectName: "keyboardConfirmation"; title: qsTr("Review keyboard changes"); standardButtons: Dialog.Ok | Dialog.Cancel; contentItem: PlainLabel { text: keyboardManager.review; LayoutMirroring.enabled: win.rtl } onAccepted: keyboardManager.test() }
    PanelDialog { id: discard; title: qsTr("Discard keyboard draft changes?"); standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: PlainLabel { text: qsTr("Saved profiles and the current desktop keyboard settings are unchanged."); LayoutMirroring.enabled: win.rtl }
        onAccepted: { if (win.pendingAction === "load") keyboardManager.load(win.pendingFile); else if (win.pendingAction === "refresh") keyboardManager.refresh(); else { win.allowClose = true; win.close() } }
    }
    PanelDialog { id: help; title: qsTr("Wren shortcuts"); standardButtons: Dialog.Close; contentItem: PlainLabel { LayoutMirroring.enabled: win.rtl; text: qsTr("Ctrl+Return: review keyboard test\nCtrl+R: read current settings\nCtrl+W: close (reverts an active test first)\nF1: help\n\nSaved profiles are drafts. Review validates them with xkbcli. Confirming starts a 30-second runtime test; Keep writes a marked block to input.lua, preserving other content. Timeout or Revert restores previous runtime settings. If Wren crashes during a test, reload Hyprland to restore the saved configuration. This initial tool supports desktop XKB options, not arbitrary key-to-key mappings or console keyboards.") } }
    Shortcut { sequence: "Ctrl+Return"; enabled: !keyboardManager.busy && !keyboardManager.trial; onActivated: keyboardManager.preview() }
    Shortcut { sequence: "Ctrl+R"; enabled: !keyboardManager.busy && !keyboardManager.trial; onActivated: win.readCurrent() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Component.onCompleted: keyboardManager.refresh()
}
