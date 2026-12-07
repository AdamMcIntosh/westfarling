import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1100; height: 820; minimumWidth: 850; minimumHeight: 650
    visible: true; title: qsTr("Cuttlefish — Monitor Profiles"); color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.roundedScale: theme.radius
    Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground
    LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true
    onClosing: function(close) { if (monitorProfiles.busy) close.accepted = false; else if (monitorProfiles.dirty && !discardClose) { close.accepted = false; closeDialog.open() } }
    property bool discardClose: false
    property string pendingProfile: ""
    component PlainLabel: Label { color: theme.foreground; textFormat: Text.PlainText; wrapMode: Text.WordWrap }
    component ActionButton: Button { id: action; contentItem: Label { text: action.text; color: theme.foreground; textFormat: Text.PlainText; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; opacity: action.enabled ? 1 : 0.4 } }
    component PanelDialog: Dialog {
        id: panel
        anchors.centerIn: Overlay.overlay
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
        footer: DialogButtonBox {
            standardButtons: panel.standardButtons
            onAccepted: panel.accept()
            onRejected: panel.reject()
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
            LayoutMirroring.childrenInherit: true
        }
    }
    function refresh() { if (monitorProfiles.dirty) refreshDialog.open(); else monitorProfiles.refresh() }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 24; spacing: 12
        RowLayout {
            PlainLabel { text: win.title; font.pixelSize: 24; font.bold: true; Layout.fillWidth: true }
            ActionButton { text: qsTr("Refresh"); enabled: !monitorProfiles.busy; onClicked: win.refresh() }
            ActionButton { text: qsTr("Help"); onClicked: help.open() }
        }
        PlainLabel { Layout.fillWidth: true; text: qsTr("Set supported DDC monitor controls. Changes remain in a draft until you review and apply them.") }
        PlainLabel { Layout.fillWidth: true; visible: monitorProfiles.stale; text: qsTr("Refresh required before editing or applying. Profiles never apply automatically on login or reconnect.") }
        RowLayout {
            Layout.fillWidth: true
            ComboBox { id: profiles; Layout.fillWidth: true; model: monitorProfiles.profiles; textRole: "name"; valueRole: "file"; enabled: !monitorProfiles.busy }
            ActionButton { text: qsTr("Load draft"); enabled: !monitorProfiles.busy && !monitorProfiles.stale && profiles.currentIndex >= 0; onClicked: { win.pendingProfile = profiles.currentValue; if (monitorProfiles.dirty) loadDialog.open(); else monitorProfiles.loadProfile(win.pendingProfile) } }
            TextField { id: profileName; Layout.preferredWidth: 210; placeholderText: qsTr("New profile name"); maximumLength: 80; enabled: !monitorProfiles.busy }
            ActionButton { text: qsTr("Save draft"); enabled: !monitorProfiles.busy && !monitorProfiles.stale && profileName.text.trim().length > 0; onClicked: monitorProfiles.saveProfile(profileName.text) }
        }
        RowLayout {
            PlainLabel { text: qsTr("Linked brightness (%)") }
            SpinBox { id: linked; from: 0; to: 100; value: 50; editable: true; enabled: !monitorProfiles.busy && !monitorProfiles.stale }
            ActionButton { text: qsTr("Set all drafts"); enabled: linked.enabled; onClicked: monitorProfiles.linkBrightness(linked.value) }
            Item { Layout.fillWidth: true }
            BusyIndicator { running: monitorProfiles.busy; visible: running; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
            ActionButton { text: qsTr("Cancel operation"); visible: monitorProfiles.busy; onClicked: monitorProfiles.cancel() }
        }
        ScrollView {
            Layout.fillWidth: true; Layout.fillHeight: true; clip: true; contentWidth: availableWidth
            ColumnLayout {
                width: parent.width; spacing: 12
                Repeater {
                    model: monitorProfiles.monitors
                    delegate: Frame {
                        id: monitorCard
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        ColumnLayout {
                            anchors.fill: parent
                            PlainLabel { Layout.fillWidth: true; font.bold: true; text: monitorCard.modelData.connector + " · " + monitorCard.modelData.name }
                            PlainLabel { Layout.fillWidth: true; visible: monitorCard.modelData.features.length === 0; text: qsTr("No supported DDC controls were readable. Built-in panels may not support DDC/CI; check the monitor menu and device permissions.") }
                            Repeater {
                                model: monitorCard.modelData.features
                                delegate: RowLayout {
                                    id: controlRow
                                    required property var modelData
                                    Layout.fillWidth: true
                                    PlainLabel { Layout.preferredWidth: 180; text: controlRow.modelData.code === "10" ? qsTr("Brightness") : controlRow.modelData.code === "12" ? qsTr("Contrast") : qsTr("Monitor volume") }
                                    PlainLabel { Layout.fillWidth: true; text: qsTr("Current %1 · maximum %2").arg(controlRow.modelData.current).arg(controlRow.modelData.maximum) }
                                    SpinBox { objectName: "monitorValue"; from: 0; to: controlRow.modelData.maximum; value: controlRow.modelData.target; editable: true; enabled: !monitorProfiles.busy && !monitorProfiles.stale; onValueModified: monitorProfiles.setTarget(monitorCard.index, controlRow.modelData.code, value) }
                                }
                            }
                        }
                    }
                }
                PlainLabel { Layout.fillWidth: true; visible: monitorProfiles.monitors.length === 0 && !monitorProfiles.busy; text: qsTr("No monitors loaded. Refresh to discover DDC displays.") }
            }
        }
        ScrollView { Layout.fillWidth: true; Layout.preferredHeight: Math.min(status.implicitHeight + 8, 110); visible: status.text.length > 0; clip: true; contentWidth: availableWidth
            TextArea { id: status; text: monitorProfiles.message; readOnly: true; textFormat: TextEdit.PlainText; wrapMode: TextEdit.Wrap; color: theme.foreground; background: null }
        }
        RowLayout {
            PlainLabel { Layout.fillWidth: true; text: qsTr("Profiles are tied to monitor EDID and connector. Applying saves previous values for manual recovery.") }
            ActionButton { objectName: "monitorReview"; text: qsTr("Review changes"); enabled: monitorProfiles.dirty && !monitorProfiles.busy && !monitorProfiles.stale; onClicked: if (monitorProfiles.preview()) reviewDialog.open() }
        }
    }
    PanelDialog {
        id: reviewDialog; objectName: "monitorReviewDialog"; anchors.centerIn: parent; width: Math.min(760, win.width - 60); modal: true; focus: true; title: qsTr("Apply monitor changes?")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: ColumnLayout {
            LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft; LayoutMirroring.childrenInherit: true
            PlainLabel { Layout.fillWidth: true; text: qsTr("Controls are applied one at a time. If a monitor disconnects or rejects a value, earlier changes may remain. Refresh before loading the previous-values profile.") }
            ScrollView { Layout.fillWidth: true; Layout.preferredHeight: 240; clip: true; contentWidth: availableWidth; TextArea { text: monitorProfiles.review; readOnly: true; textFormat: TextEdit.PlainText; wrapMode: TextEdit.Wrap; color: theme.foreground } }
        }
        onAccepted: monitorProfiles.apply()
    }
    PanelDialog { id: refreshDialog; anchors.centerIn: parent; modal: true; focus: true; title: qsTr("Discard draft and refresh?"); standardButtons: Dialog.Ok | Dialog.Cancel; onAccepted: monitorProfiles.refresh() }
    PanelDialog { id: loadDialog; anchors.centerIn: parent; modal: true; focus: true; title: qsTr("Replace draft with profile values?"); standardButtons: Dialog.Ok | Dialog.Cancel; onAccepted: monitorProfiles.loadProfile(win.pendingProfile) }
    PanelDialog { id: closeDialog; anchors.centerIn: parent; modal: true; focus: true; title: qsTr("Close and discard draft changes?"); standardButtons: Dialog.Ok | Dialog.Cancel; onAccepted: { win.discardClose = true; win.close() } }
    PanelDialog {
        id: help; objectName: "monitorHelp"; anchors.centerIn: parent; width: Math.min(760, win.width - 60); modal: true; focus: true; title: qsTr("Cuttlefish shortcuts"); standardButtons: Dialog.Close
        contentItem: PlainLabel { text: qsTr("Ctrl+R: refresh\nCtrl+Return: review changes\nCtrl+W / Ctrl+Q: close\nF1 / Ctrl+?: help\n\nRead supported brightness, contrast and monitor volume through ddcutil. Values use each monitor's native range. Save creates a new profile; loading changes only the draft. Linked brightness sets the same percentage across supported displays. Input switching, power, rotation and laptop backlight controls are not included."); LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft }
    }
    Shortcut { sequence: "Ctrl+R"; enabled: !monitorProfiles.busy; onActivated: win.refresh() }
    Shortcut { sequence: "Ctrl+Return"; enabled: !monitorProfiles.busy; onActivated: if (monitorProfiles.preview()) reviewDialog.open() }
    Shortcut { sequences: ["Ctrl+W", "Ctrl+Q"]; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.open() }
    Component.onCompleted: monitorProfiles.refresh()
}
