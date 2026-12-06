import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1040; height: 760
    minimumWidth: 840; minimumHeight: 680
    visible: true
    title: qsTr("Dírhaval — Bulk Rename")
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    property var files: initialRenameFiles
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    function preview() { renamer.preview(files, find.text, replacement.text, regex.checked, matchCase.checked, extension.checked) }
    function selectFiles(urls) { files = urls; renamer.invalidate() }
    onClosing: function(close) { if (renamer.busy) { close.accepted = false; renamer.cancel() } }
    Connections { target: filePicker; function onSelected(urls) { win.selectFiles(urls) } }
    Shortcut { sequence: "Ctrl+O"; enabled: !renamer.busy; onActivated: filePicker.openFiles() }
    Shortcut { sequence: "Ctrl+Return"; enabled: !renamer.busy; onActivated: win.preview() }
    Shortcut { sequence: "Ctrl+Z"; enabled: !renamer.busy && renamer.hasJournal; onActivated: recoverDialog.open() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.open() }
    DropArea {
        anchors.fill: parent
        enabled: !renamer.busy
        onDropped: function(drop) { if (drop.hasUrls) win.selectFiles(drop.urls) }
    }
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 24; spacing: 10
            Label { text: qsTr("Dírhaval — Bulk Rename"); font.pixelSize: 24; font.bold: true }
            Label { text: qsTr("Rename regular files in their existing folders. Review every new name before applying."); Layout.fillWidth: true; wrapMode: Text.Wrap }
            RowLayout {
                Button { text: qsTr("Select files…"); enabled: !renamer.busy; onClicked: filePicker.openFiles(); Material.roundedScale: theme.radius }
                Label { text: qsTr("%1 files selected — or drop files here").arg(win.files.length); Layout.fillWidth: true; wrapMode: Text.Wrap }
            }
            RowLayout {
                Layout.fillWidth: true; enabled: !renamer.busy
                TextField { id: find; objectName: "renameFind"; Layout.fillWidth: true; placeholderText: qsTr("Find"); onTextChanged: renamer.invalidate(); Material.roundedScale: theme.radius }
                TextField { id: replacement; objectName: "renameReplacement"; Layout.fillWidth: true; placeholderText: qsTr("Replace with"); onTextChanged: renamer.invalidate(); Material.roundedScale: theme.radius }
            }
            Flow {
                Layout.fillWidth: true
                enabled: !renamer.busy
                CheckBox { id: regex; text: qsTr("Regular expression"); onToggled: renamer.invalidate() }
                CheckBox { id: matchCase; text: qsTr("Match case"); checked: true; onToggled: renamer.invalidate() }
                CheckBox { id: extension; text: qsTr("Include extension"); onToggled: renamer.invalidate() }
            }
            Label { visible: regex.checked; text: qsTr("Use \\1, \\2, … for captured groups in the replacement."); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.7 }
            RowLayout {
                Button { objectName: "renamePreview"; text: qsTr("Preview"); enabled: !renamer.busy; onClicked: win.preview(); Material.roundedScale: theme.radius }
                Button { objectName: "renameApply"; text: qsTr("Apply rename…"); enabled: renamer.canApply; onClicked: applyDialog.open(); Material.roundedScale: theme.radius }
                Button { text: qsTr("Cancel"); visible: renamer.busy; onClicked: renamer.cancel(); Material.roundedScale: theme.radius }
                BusyIndicator { running: renamer.busy; visible: running; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
                Item { Layout.fillWidth: true }
            }
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true
                color: theme.colors.lighter_background || theme.background
                border.color: theme.colors.selection; radius: theme.radius
                ListView {
                    id: previewList; objectName: "renameList"
                    anchors.fill: parent; anchors.margins: 12
                    clip: true; spacing: 10; model: renamer.rows
                    ScrollBar.vertical: ScrollBar {}
                    delegate: ColumnLayout {
                        required property var modelData
                        width: ListView.view.width - 16
                        spacing: 3
                        Label { text: qsTr("Before: %1").arg(modelData.from); Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; textFormat: Text.PlainText; opacity: 0.7 }
                        Label { text: qsTr("After: %1").arg(modelData.to); Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; textFormat: Text.PlainText; color: modelData.issue ? theme.colors.red : theme.foreground }
                        Label { visible: text.length > 0; text: modelData.issue; color: theme.colors.red; Layout.fillWidth: true; wrapMode: Text.Wrap }
                        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: theme.colors.selection }
                    }
                }
                Label { anchors.centerIn: parent; width: parent.width - 48; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; visible: previewList.count === 0; text: qsTr("Select files, enter a rename rule, then preview the changes.") }
            }
            Label { objectName: "renameMessage"; visible: text.length > 0; text: renamer.message; textFormat: Text.PlainText; Layout.fillWidth: true; wrapMode: Text.Wrap }
            Label { visible: renamer.hasJournal; text: renamer.completed ? qsTr("A saved batch can be undone. Forget it only when you no longer need undo.") : qsTr("An unfinished batch needs recovery. Keep its record until the original names are restored."); Layout.fillWidth: true; wrapMode: Text.Wrap; color: theme.accent }
            RowLayout {
                visible: renamer.hasJournal; enabled: !renamer.busy
                Button { text: qsTr("Undo / Recover…"); onClicked: recoverDialog.open(); Material.roundedScale: theme.radius }
                Button { text: qsTr("Forget undo…"); enabled: renamer.completed; onClicked: forgetDialog.open(); Material.roundedScale: theme.radius }
            }
            Label { text: qsTr("Ctrl+O: select files · Ctrl+Enter: preview · Ctrl+Z: undo · F1: help"); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.6 }
        }
    }
    component ConfirmDialog: Dialog {
        id: confirmation
        anchors.centerIn: Overlay.overlay
        modal: true; focus: true; width: Math.min(win.width - 48, 560)
        standardButtons: Dialog.Ok | Dialog.Cancel
        Material.roundedScale: theme.radius
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.radius }
        property string explanation
        contentItem: Label { text: confirmation.explanation; wrapMode: Text.Wrap; LayoutMirroring.enabled: win.rightToLeft }
    }
    ConfirmDialog {
        id: applyDialog; objectName: "renameConfirm"
        title: qsTr("Apply these names?")
        explanation: qsTr("Only the previewed files will be renamed. Existing files are never overwritten. An undo record will be saved.")
        onAccepted: renamer.apply()
    }
    ConfirmDialog {
        id: recoverDialog
        title: qsTr("Restore original names?")
        explanation: qsTr("Restore the saved batch. If files were changed, moved, or replaced, recovery stops and keeps the record.")
        onAccepted: renamer.recover()
    }
    ConfirmDialog {
        id: forgetDialog
        title: qsTr("Remove the undo record?")
        explanation: qsTr("The renamed files stay as they are. You will no longer be able to undo this batch.")
        onAccepted: { renamer.forget(); win.files = [] }
    }
    ConfirmDialog {
        id: help; objectName: "renameHelp"
        title: qsTr("Keyboard shortcuts")
        standardButtons: Dialog.Ok
        explanation: qsTr("Ctrl+O: select files\nCtrl+Enter: preview\nCtrl+Z: undo or recover\nCtrl+W: close this window\nF1 or Ctrl+?: help\n\nOnly regular files are supported. Folders, symlinks, and hard-linked files are excluded. The final extension is preserved unless Include extension is selected.")
    }
}
