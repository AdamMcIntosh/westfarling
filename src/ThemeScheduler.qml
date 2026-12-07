import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 920; height: 740; minimumWidth: 780; minimumHeight: 650
    visible: true; title: qsTr("Moth — Theme Scheduler"); color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property bool allowClose: false
    property bool reloadPending: false
    function requestReload() { if (themeScheduler.dirty) { reloadPending = true; discard.open() } else themeScheduler.reload() }
    function review() { if (themeScheduler.preview()) confirmation.open() }
    onClosing: function(event) {
        if (themeScheduler.busy) event.accepted = false
        else if (themeScheduler.dirty && !allowClose) { event.accepted = false; reloadPending = false; discard.open() }
    }
    Shortcut { sequence: "Ctrl+S"; enabled: !themeScheduler.busy; onActivated: win.review() }
    Shortcut { sequence: "Ctrl+R"; enabled: !themeScheduler.busy; onActivated: win.requestReload() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.open() }
    component ActionButton: Button { Material.roundedScale: theme.radius }
    component PlainLabel: Label { textFormat: Text.PlainText; wrapMode: Text.Wrap }
    component PanelDialog: Dialog {
        anchors.centerIn: Overlay.overlay; width: Math.min(720, win.width - 48)
        modal: true; focus: true; Material.roundedScale: theme.radius
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
    }
    Item {
        anchors.fill: parent; LayoutMirroring.enabled: win.rightToLeft; LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 24; spacing: 16
            RowLayout {
                PlainLabel { Layout.fillWidth: true; text: qsTr("Moth — Theme Scheduler"); font.pixelSize: 24; font.bold: true }
                ActionButton { text: qsTr("Help"); onClicked: help.open() }
            }
            PlainLabel { Layout.fillWidth: true; text: qsTr("Choose two daily theme switches. The schedule runs while your graphical session is active, even after you close this window.") }
            ScrollView {
                id: scroller; Layout.fillWidth: true; Layout.fillHeight: true; contentWidth: availableWidth; clip: true
                ColumnLayout {
                    width: scroller.availableWidth; spacing: 16; enabled: !themeScheduler.busy
                    Switch { objectName: "mothEnabled"; text: qsTr("Enable automatic theme switching"); checked: themeScheduler.draft.enabled; onToggled: themeScheduler.setField("enabled", checked) }
                    GridLayout {
                        Layout.fillWidth: true; columns: 2; columnSpacing: 24; rowSpacing: 12
                        PlainLabel { text: qsTr("Light theme"); Layout.fillWidth: true }
                        PlainLabel { text: qsTr("Switch time (24-hour)"); Layout.preferredWidth: 220 }
                        ComboBox { objectName: "mothLight"; Layout.fillWidth: true; model: themeScheduler.themes; currentIndex: model.indexOf(themeScheduler.draft.lightTheme); onActivated: themeScheduler.setField("lightTheme", currentText); Material.roundedScale: theme.radius }
                        TextField { objectName: "mothLightAt"; text: themeScheduler.draft.lightAt; placeholderText: "07:00"; onTextEdited: themeScheduler.setField("lightAt", text); Material.roundedScale: theme.radius }
                        PlainLabel { text: qsTr("Dark theme"); Layout.fillWidth: true }
                        PlainLabel { text: qsTr("Switch time (24-hour)"); Layout.preferredWidth: 220 }
                        ComboBox { objectName: "mothDark"; Layout.fillWidth: true; model: themeScheduler.themes; currentIndex: model.indexOf(themeScheduler.draft.darkTheme); onActivated: themeScheduler.setField("darkTheme", currentText); Material.roundedScale: theme.radius }
                        TextField { objectName: "mothDarkAt"; text: themeScheduler.draft.darkAt; placeholderText: "19:00"; onTextEdited: themeScheduler.setField("darkAt", text); Material.roundedScale: theme.radius }
                    }
                    PlainLabel { Layout.fillWidth: true; text: qsTr("Times follow the local timezone. Missed calendar switches are checked after login or resume; the computer is not woken for a theme change.") }
                    RowLayout {
                        ActionButton { text: qsTr("Pause for one hour"); enabled: themeScheduler.draft.enabled; onClicked: { themeScheduler.pauseHour(); win.review() } }
                        ActionButton { text: qsTr("Resume schedule"); enabled: themeScheduler.draft.enabled; onClicked: { themeScheduler.resume(); win.review() } }
                    }
                    PlainLabel { Layout.fillWidth: true; text: themeScheduler.draft.pauseUntil > 0 ? qsTr("Pause ends: %1").arg(new Date(themeScheduler.draft.pauseUntil * 1000).toLocaleString(Qt.locale())) : qsTr("Not paused") }
                    PlainLabel { text: qsTr("Last scheduled operation"); font.bold: true }
                    PlainLabel { Layout.fillWidth: true; text: themeScheduler.status }
                }
            }
            PlainLabel { Layout.fillWidth: true; text: themeScheduler.message; visible: text.length > 0 }
            RowLayout {
                PlainLabel { Layout.fillWidth: true; text: themeScheduler.dirty ? qsTr("Unsaved changes") : qsTr("No unsaved changes") }
                BusyIndicator { visible: themeScheduler.busy; running: visible; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
                ActionButton { text: qsTr("Reload"); enabled: !themeScheduler.busy; onClicked: win.requestReload() }
                ActionButton { text: qsTr("Review schedule"); enabled: !themeScheduler.busy; onClicked: win.review() }
            }
        }
    }
    PanelDialog {
        id: confirmation; objectName: "mothConfirmation"; title: qsTr("Review schedule")
        standardButtons: Dialog.Save | Dialog.Cancel
        onAccepted: themeScheduler.apply()
        contentItem: PlainLabel { text: themeScheduler.review }
    }
    PanelDialog {
        id: discard; title: qsTr("Discard unsaved changes?"); standardButtons: Dialog.Discard | Dialog.Cancel
        onDiscarded: { if (win.reloadPending) themeScheduler.reload(); else { win.allowClose = true; win.close() } }
        contentItem: PlainLabel { text: qsTr("Your draft has not been saved.") }
    }
    PanelDialog {
        id: help; title: qsTr("Moth shortcuts"); standardButtons: Dialog.Close
        contentItem: PlainLabel { text: qsTr("Ctrl+S: review schedule\nCtrl+R: reload\nCtrl+W / Ctrl+Q: close\nF1 / Ctrl+?: help\n\nSave installs a per-user systemd timer. Turn off automatic switching and save to disable it. A one-hour pause keeps your chosen theme until the pause expires. Manual theme changes otherwise last until the next scheduled event. Use Bowerbird to edit themes.") }
    }
}
