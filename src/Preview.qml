import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 800; height: 600
    minimumWidth: 680; minimumHeight: 540
    visible: true
    title: qsTr("Lynx — Quick Preview")
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property bool hiddenForPreview: false
    Component.onCompleted: { if (initialPreviewFiles.length) quickPreview.setFiles(initialPreviewFiles) }
    onClosing: { hiddenForPreview = false; quickPreview.release() }
    Connections {
        target: quickPreview
        function onPreviewRequested() { win.hiddenForPreview = true; win.hide() }
        function onChanged() {
            if (win.hiddenForPreview && !quickPreview.active && !quickPreview.busy) {
                win.hiddenForPreview = false; win.show(); win.raise(); win.requestActivate()
            }
        }
    }
    Shortcut { sequence: "Escape"; enabled: !help.opened; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+B"; enabled: !quickPreview.busy; onActivated: quickPreview.browse() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        DropArea { anchors.fill: parent; enabled: !quickPreview.busy; onDropped: function(drop) { if (drop.hasUrls) { quickPreview.setFiles(drop.urls); drop.acceptProposedAction() } } }
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 24; spacing: 12
            Label { text: qsTr("Lynx — Quick Preview"); font.pixelSize: 24; font.bold: true; Layout.fillWidth: true; wrapMode: Text.Wrap }
            Label { text: qsTr("Drop files here to preview them with Sushi. Browse your files with Strata."); Layout.fillWidth: true; wrapMode: Text.Wrap }
            RowLayout {
                TextField {
                    id: path; objectName: "previewPath"; Layout.fillWidth: true
                    placeholderText: qsTr("Local file path"); enabled: !quickPreview.busy
                    onAccepted: quickPreview.setPath(text); Material.roundedScale: theme.radius
                }
                Button { text: qsTr("Preview"); enabled: !quickPreview.busy && path.text.length > 0; onClicked: quickPreview.setPath(path.text); Material.roundedScale: theme.radius }
            }
            RowLayout {
                Button { text: qsTr("Browse in Strata"); enabled: !quickPreview.busy; onClicked: quickPreview.browse(); Material.roundedScale: theme.radius }
                Item { Layout.fillWidth: true }
                Button { text: qsTr("Help"); onClicked: help.open(); Material.roundedScale: theme.radius }
            }
            Label { text: quickPreview.message; Layout.fillWidth: true; wrapMode: Text.Wrap; Accessible.role: Accessible.StaticText }
            BusyIndicator { running: quickPreview.busy; visible: running; Layout.alignment: Qt.AlignHCenter }
            ListView {
                objectName: "previewFiles"; Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                model: quickPreview.files; spacing: 4
                ScrollBar.vertical: ScrollBar {}
                delegate: ItemDelegate {
                    required property var modelData
                    required property int index
                    width: ListView.view.width; text: modelData.name
                    highlighted: index === quickPreview.index; enabled: !quickPreview.busy
                    onClicked: quickPreview.show(index)
                    ToolTip.visible: hovered; ToolTip.text: modelData.path
                    Material.roundedScale: theme.radius
                }
            }
            Label { text: qsTr("In Sushi: arrows navigate; Escape returns here. File support depends on Sushi and its installed viewers."); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.8 }
        }
    }
    Dialog {
        id: help; objectName: "previewHelp"; title: qsTr("About quick preview")
        anchors.centerIn: Overlay.overlay; width: Math.min(win.width - 48, 620)
        modal: true; focus: true; standardButtons: Dialog.Close
        Material.roundedScale: theme.radius
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.radius }
        contentItem: Label {
            text: qsTr("Select up to 200 local files. Use Strata’s Lynx action, drag files here, or enter a path. Lynx never edits the files. Sushi opens a separate preview window; its Open action uses your existing file associations. Use Browse in Strata to reveal the selected file. Closing Lynx does not close other applications’ previews.")
            wrapMode: Text.Wrap; LayoutMirroring.enabled: win.rightToLeft
        }
        Component.onCompleted: { footer.LayoutMirroring.enabled = win.rightToLeft; footer.LayoutMirroring.childrenInherit = true }
    }
}
