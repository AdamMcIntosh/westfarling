import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1080; height: 820
    minimumWidth: 860; minimumHeight: 740
    visible: true
    title: qsTr("Pufferfish — Image Resizer")
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property var files: initialResizeFiles
    property url folder: ""
    function preview() { resizer.preview(files, folder, targetWidth.value, targetHeight.value, mode.currentIndex === 1, format.currentIndex === 0 ? "png" : "jpeg", quality.value) }
    function selectFiles(urls) { files = urls; resizer.invalidate() }
    function selectFolder(urls) { if (urls.length) { folder = urls[0]; resizer.invalidate() } }
    onClosing: function(close) { if (resizer.busy) { close.accepted = false; resizer.cancel() } }
    Connections { target: imagePicker; function onSelected(urls) { win.selectFiles(urls) } }
    Connections { target: outputPicker; function onSelected(urls) { win.selectFolder(urls) } }
    Shortcut { sequence: "Ctrl+O"; enabled: !resizer.busy; onActivated: imagePicker.openImages() }
    Shortcut { sequence: "Ctrl+Return"; enabled: !resizer.busy; onActivated: win.preview() }
    Shortcut { sequence: "Ctrl+S"; enabled: resizer.canExport; onActivated: exportDialog.open() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.open() }
    DropArea { anchors.fill: parent; enabled: !resizer.busy; onDropped: function(drop) { if (drop.hasUrls) win.selectFiles(drop.urls) } }
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 24; spacing: 10
            Label { text: qsTr("Pufferfish — Image Resizer"); font.pixelSize: 24; font.bold: true }
            Label { text: qsTr("Resize copies of your images. Original files are never replaced."); Layout.fillWidth: true; wrapMode: Text.Wrap }
            RowLayout {
                Button { text: qsTr("Select images…"); enabled: !resizer.busy; onClicked: imagePicker.openImages(); Material.roundedScale: theme.radius }
                Label { text: qsTr("Selected: %1 — or drop images here").arg(win.files.length); Layout.fillWidth: true; wrapMode: Text.Wrap }
                Button { text: qsTr("Output folder…"); enabled: !resizer.busy; onClicked: outputPicker.openFolder(); Material.roundedScale: theme.radius }
            }
            Label { text: win.folder.toString() || qsTr("Choose an output folder before previewing."); textFormat: Text.PlainText; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; opacity: 0.7 }
            GridLayout {
                columns: 4; Layout.fillWidth: true; enabled: !resizer.busy
                Label { text: qsTr("Width (px)") }
                Label { text: qsTr("Height (px)") }
                Label { text: qsTr("Resize mode") }
                Label { text: qsTr("Output format") }
                SpinBox { id: targetWidth; objectName: "resizeWidth"; from: 1; to: 16384; value: 1280; editable: true; Layout.fillWidth: true; onValueChanged: resizer.invalidate(); Material.roundedScale: theme.radius }
                SpinBox { id: targetHeight; objectName: "resizeHeight"; from: 1; to: 16384; value: 720; editable: true; Layout.fillWidth: true; onValueChanged: resizer.invalidate(); Material.roundedScale: theme.radius }
                ComboBox { id: mode; objectName: "resizeMode"; model: [qsTr("Fit inside"), qsTr("Fill / center crop")]; Layout.fillWidth: true; onCurrentIndexChanged: resizer.invalidate(); Material.roundedScale: theme.radius }
                ComboBox { id: format; objectName: "resizeFormat"; model: ["PNG", "JPEG"]; Layout.fillWidth: true; onCurrentIndexChanged: resizer.invalidate(); Material.roundedScale: theme.radius }
            }
            RowLayout {
                visible: format.currentIndex === 1; enabled: !resizer.busy
                Label { text: qsTr("JPEG quality") }
                SpinBox { id: quality; from: 1; to: 100; value: 90; editable: true; onValueChanged: resizer.invalidate(); Material.roundedScale: theme.radius }
                Label { text: qsTr("Transparency becomes white in JPEG."); Layout.fillWidth: true; wrapMode: Text.Wrap }
            }
            Label { text: mode.currentIndex === 0 ? qsTr("Fit keeps the whole image within these bounds. Smaller images are enlarged.") : qsTr("Fill crops the center to exactly these dimensions. Smaller images are enlarged."); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.7 }
            RowLayout {
                Button { objectName: "resizePreview"; text: qsTr("Preview"); enabled: !resizer.busy; onClicked: win.preview(); Material.roundedScale: theme.radius }
                Button { objectName: "resizeExport"; text: qsTr("Export copies…"); enabled: resizer.canExport; onClicked: exportDialog.open(); Material.roundedScale: theme.radius }
                Button { text: qsTr("Cancel"); visible: resizer.busy; onClicked: resizer.cancel(); Material.roundedScale: theme.radius }
                ProgressBar { visible: resizer.busy; Layout.fillWidth: true; from: 0; to: Math.max(1, win.files.length); value: resizer.progress }
                Label { visible: resizer.busy; text: qsTr("Processed: %1").arg(resizer.progress) }
            }
            Rectangle {
                Layout.fillWidth: true; Layout.fillHeight: true
                color: theme.colors.lighter_background || theme.background
                border.color: theme.colors.selection; radius: theme.radius
                ListView {
                    id: list; objectName: "resizeList"; anchors.fill: parent; anchors.margins: 12
                    clip: true; spacing: 16; model: resizer.rows
                    ScrollBar.vertical: ScrollBar {}
                    delegate: RowLayout {
                        required property var modelData
                        width: ListView.view.width - 16; spacing: 20
                        Rectangle {
                            Layout.preferredWidth: 220; Layout.preferredHeight: 160
                            color: "#808080"
                            Image { anchors.fill: parent; anchors.margins: 6; source: modelData.thumbnail; fillMode: Image.PreserveAspectFit; asynchronous: true }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            Label { text: modelData.input; textFormat: Text.PlainText; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; opacity: 0.7 }
                            Label { text: qsTr("%1 × %2 → %3 × %4 px").arg(modelData.sourceWidth).arg(modelData.sourceHeight).arg(modelData.width).arg(modelData.height); font.bold: true }
                            Label { text: modelData.output; textFormat: Text.PlainText; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere }
                            Label { visible: text.length > 0; text: modelData.issue; color: theme.colors.red; Layout.fillWidth: true; wrapMode: Text.Wrap }
                            Label { visible: modelData.saved; text: qsTr("Saved"); color: theme.accent }
                        }
                    }
                }
                Label { anchors.centerIn: parent; width: parent.width - 48; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; visible: list.count === 0; text: qsTr("Select images and an output folder, then preview the resized copies.") }
            }
            Label { objectName: "resizeMessage"; text: resizer.message; visible: text.length > 0; textFormat: Text.PlainText; Layout.fillWidth: true; wrapMode: Text.Wrap }
            Label { text: qsTr("Static PNG, JPEG, BMP input · PNG or JPEG output · Ctrl+O: select · Ctrl+Enter: preview · Ctrl+S: export · F1: help"); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.6 }
        }
    }
    component ResizeDialog: Dialog {
        id: dialog
        anchors.centerIn: Overlay.overlay; modal: true; focus: true
        width: Math.min(win.width - 48, 600)
        standardButtons: Dialog.Ok | Dialog.Cancel
        Material.roundedScale: theme.radius
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.radius }
        property string explanation
        contentItem: Label { text: dialog.explanation; wrapMode: Text.Wrap; LayoutMirroring.enabled: win.rightToLeft }
    }
    ResizeDialog {
        id: exportDialog; objectName: "resizeConfirm"
        title: qsTr("Export these copies?")
        explanation: qsTr("Write new files to the previewed paths. Existing files are never overwritten. If canceled or interrupted, completed copies remain in the output folder.")
        onAccepted: resizer.exportImages()
    }
    ResizeDialog {
        id: help; objectName: "resizeHelp"; title: qsTr("Keyboard shortcuts")
        standardButtons: Dialog.Ok
        explanation: qsTr("Ctrl+O: select images\nCtrl+Enter: preview\nCtrl+S: confirm export\nCtrl+W: close this window\nF1 or Ctrl+?: help\n\nFit preserves the full image. Fill crops the center. EXIF orientation is applied. Metadata preservation is not guaranteed. PNG keeps transparency; JPEG uses a white background. Limits: 500 images, 32 megapixels, 256 MiB per input. Animated images are excluded.")
    }
}
