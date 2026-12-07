import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1050; height: 780; minimumWidth: 800; minimumHeight: 620
    visible: true; title: qsTr("Badger — Hosts Editor")
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property bool loading: true
    property bool allowClose: false
    property string pending: ""
    function request(action) {
        if (hostsEditor.dirty) { pending = action; discard.open() }
        else proceed(action)
    }
    function proceed(action) {
        if (action === "close") { allowClose = true; win.close() }
        else if (action === "reload") hostsEditor.reload()
        else if (action === "restore") { if (hostsEditor.preview(true)) confirmation.open() }
    }
    function review() { if (hostsEditor.preview(false)) confirmation.open() }
    Component.onCompleted: { hostsEditor.reload(); editor.text = hostsEditor.text; loading = false }
    Connections { target: hostsEditor; function onTextChanged() { win.loading = true; editor.text = hostsEditor.text; win.loading = false } }
    onClosing: function(event) {
        if (hostsEditor.busy) event.accepted = false
        else if (hostsEditor.dirty && !allowClose) { event.accepted = false; win.request("close") }
    }
    Shortcut { sequence: "Ctrl+S"; enabled: !hostsEditor.busy; onActivated: win.review() }
    Shortcut { sequence: "Ctrl+R"; enabled: !hostsEditor.busy; onActivated: win.request("reload") }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.open() }
    component ActionButton: Button { Material.roundedScale: theme.radius }
    component PlainLabel: Label { textFormat: Text.PlainText; wrapMode: Text.Wrap }
    component PanelDialog: Dialog {
        anchors.centerIn: Overlay.overlay; width: Math.min(800, win.width - 48)
        modal: true; focus: true; Material.roundedScale: theme.radius
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
    }
    Item {
        anchors.fill: parent; LayoutMirroring.enabled: win.rightToLeft; LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 24; spacing: 12
            RowLayout {
                PlainLabel { text: qsTr("Badger — Hosts Editor"); font.pixelSize: 24; font.bold: true; Layout.fillWidth: true }
                ActionButton { text: qsTr("Help"); onClicked: help.open() }
            }
            PlainLabel { Layout.fillWidth: true; text: qsTr("Edit /etc/hosts. Review changes before an authenticated save. Comments and aliases are preserved.") }
            ScrollView {
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                TextArea {
                    id: editor; objectName: "hostsText"
                    textFormat: TextEdit.PlainText; wrapMode: TextEdit.NoWrap; selectByMouse: true
                    readOnly: hostsEditor.busy; font.family: "monospace"
                    onTextChanged: if (!win.loading) hostsEditor.updateDocument(textDocument)
                }
            }
            PlainLabel { Layout.fillWidth: true; text: hostsEditor.message; visible: text.length > 0 }
            RowLayout {
                PlainLabel { Layout.fillWidth: true; text: hostsEditor.busy ? qsTr("Waiting for authentication or save…") : hostsEditor.dirty ? qsTr("Unsaved changes") : qsTr("No unsaved changes") }
                BusyIndicator { running: hostsEditor.busy; visible: running; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
                ActionButton { text: qsTr("Cancel save"); visible: hostsEditor.busy; onClicked: hostsEditor.cancel() }
                ActionButton { text: qsTr("Reload"); enabled: !hostsEditor.busy; onClicked: win.request("reload") }
                ActionButton { text: qsTr("Restore previous"); enabled: !hostsEditor.busy && hostsEditor.canRestore; onClicked: win.request("restore") }
                ActionButton { text: qsTr("Review save"); enabled: !hostsEditor.busy && hostsEditor.dirty; onClicked: win.review() }
            }
        }
    }
    PanelDialog {
        id: confirmation; objectName: "hostsConfirmation"; title: qsTr("Review hosts changes")
        standardButtons: Dialog.Save | Dialog.Cancel
        onAccepted: hostsEditor.apply()
        contentItem: ColumnLayout {
            LayoutMirroring.enabled: win.rightToLeft; LayoutMirroring.childrenInherit: true
            ScrollView {
                Layout.fillWidth: true; Layout.preferredHeight: Math.min(420, win.height - 300); contentWidth: availableWidth
                TextArea { text: hostsEditor.review; textFormat: TextEdit.PlainText; readOnly: true; selectByMouse: true; wrapMode: TextEdit.Wrap; font.family: "monospace" }
            }
            PlainLabel { Layout.fillWidth: true; text: qsTr("Save requests administrator authentication. A backup is created before replacement. Applications may cache host mappings.") }
        }
    }
    PanelDialog {
        id: discard; objectName: "hostsDiscard"; title: qsTr("Discard unsaved changes?")
        standardButtons: Dialog.Discard | Dialog.Cancel
        onDiscarded: win.proceed(win.pending)
        contentItem: PlainLabel { text: qsTr("Your draft has not been saved.") }
    }
    PanelDialog {
        id: help; title: qsTr("Badger shortcuts"); standardButtons: Dialog.Close
        contentItem: PlainLabel { text: qsTr("Ctrl+S: review save\nCtrl+R: reload\nCtrl+Z / Ctrl+Shift+Z: undo / redo typing\nCtrl+W / Ctrl+Q: close\nF1 / Ctrl+?: help\n\nEach active line needs an IPv4 or IPv6 address, a hostname, and optional aliases. Use # for comments or to disable an entry. Saves fail if another editor changed the file. Restore previous also requires review and authentication.") }
    }
}
