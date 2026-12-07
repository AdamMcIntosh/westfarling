import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1040; height: 780
    minimumWidth: 760; minimumHeight: 640
    visible: true
    title: qsTr("Beaver — File Templates")
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property url folder: typeof initialTemplateFolder !== "undefined" ? initialTemplateFolder : ""
    function preview() { templates.preview(choice.currentIndex, folder, outputName.text) }
    onClosing: function(close) { if (templates.busy) { close.accepted = false; templates.cancel() } }
    Component.onCompleted: templates.reload()
    Connections {
        target: templatePicker
        function onSelected(urls) { if (urls.length) { win.folder = urls[0]; templates.invalidate() } }
    }
    Shortcut { sequence: "Ctrl+Return"; enabled: !templates.busy; onActivated: win.preview() }
    Shortcut { sequence: "Ctrl+S"; enabled: templates.canCreate; onActivated: confirmation.open() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Escape"; enabled: !confirmation.opened && !help.opened; onActivated: { if (templates.busy) templates.cancel(); else win.close() } }
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 24; spacing: 10
            Label { text: qsTr("Beaver — File Templates"); font.pixelSize: 24; font.bold: true; Layout.fillWidth: true; wrapMode: Text.Wrap }
            Label { text: qsTr("Create a new file or folder from a reusable template."); Layout.fillWidth: true; wrapMode: Text.Wrap }
            RowLayout {
                spacing: 12
                Layout.fillWidth: true
                Label { text: qsTr("Template") }
                ComboBox {
                    id: choice; objectName: "templateChoice"
                    Layout.fillWidth: true; textRole: "name"; model: templates.catalog
                    enabled: !templates.busy; onCurrentIndexChanged: templates.invalidate()
                    Material.roundedScale: theme.radius
                }
                Button { text: qsTr("Reload"); enabled: !templates.busy; onClicked: templates.reload(); Material.roundedScale: theme.radius }
                Button { text: qsTr("Custom templates…"); onClicked: templates.openCatalog(); Material.roundedScale: theme.radius }
            }
            RowLayout {
                spacing: 12
                Layout.fillWidth: true; enabled: !templates.busy
                TextField {
                    id: outputName; objectName: "templateName"; Layout.fillWidth: true
                    placeholderText: qsTr("New name, including extension for files")
                    onTextChanged: templates.invalidate(); selectByMouse: true
                    Accessible.name: placeholderText
                    Material.roundedScale: theme.radius
                }
                Button { text: qsTr("Destination folder…"); onClicked: templatePicker.openFolder(); Material.roundedScale: theme.radius }
            }
            Label { text: win.folder.toString() || qsTr("Choose an output folder before previewing."); textFormat: Text.PlainText; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; opacity: 0.7 }
            RowLayout {
                spacing: 12
                Button { objectName: "templatePreview"; text: qsTr("Preview"); enabled: !templates.busy; onClicked: win.preview(); Material.roundedScale: theme.radius }
                Button { objectName: "templateCreate"; text: qsTr("Create…"); enabled: templates.canCreate; onClicked: confirmation.open(); Material.roundedScale: theme.radius }
                Button { text: qsTr("Cancel"); visible: templates.busy; onClicked: templates.cancel(); Material.roundedScale: theme.radius }
                BusyIndicator { running: templates.busy; visible: running; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
                Item { Layout.fillWidth: true }
                Button { text: qsTr("Help"); onClicked: help.open(); Material.roundedScale: theme.radius }
            }
            RowLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; spacing: 16
                Rectangle {
                    Layout.preferredWidth: 280; Layout.fillHeight: true
                    color: theme.colors.lighter_background || theme.background
                    border.color: theme.colors.selection; radius: theme.radius
                    ListView {
                        id: entries; objectName: "templateEntries"
                        anchors.fill: parent; anchors.margins: 8; clip: true
                        model: templates.rows; currentIndex: count ? 0 : -1
                        ScrollBar.vertical: ScrollBar {}
                        delegate: ItemDelegate {
                            required property var modelData
                            required property int index
                            width: ListView.view.width - 12
                            highlighted: ListView.isCurrentItem
                            contentItem: Label {
                                text: modelData.path + (modelData.directory ? "/" : "")
                                textFormat: Text.PlainText; wrapMode: Text.WrapAnywhere
                            }
                            onClicked: entries.currentIndex = index
                        }
                    }
                    Label { anchors.centerIn: parent; width: parent.width - 32; visible: entries.count === 0; text: qsTr("Preview to see what will be created."); wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter }
                }
                ScrollView {
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                    TextArea {
                        objectName: "templateContent"; readOnly: true; selectByMouse: true
                        text: entries.currentIndex >= 0 && entries.currentIndex < templates.rows.length ? (templates.rows[entries.currentIndex].directory ? qsTr("Folder") : templates.rows[entries.currentIndex].content) : ""
                        textFormat: TextEdit.PlainText; wrapMode: TextEdit.WrapAnywhere
                        Accessible.name: qsTr("Content preview")
                    }
                }
            }
            Label { text: templates.message; textFormat: Text.PlainText; visible: text.length > 0; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere }
            Label { text: qsTr("Ctrl+Enter: preview · Ctrl+S: create · F1: help"); opacity: 0.6; Layout.fillWidth: true; wrapMode: Text.Wrap }
        }
    }
    Dialog {
        id: confirmation; objectName: "templateConfirm"
        anchors.centerIn: Overlay.overlay; modal: true; focus: true
        title: qsTr("Create from this preview?")
        width: Math.min(520, win.width - 48)
        standardButtons: Dialog.Ok | Dialog.Cancel
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.radius }
        contentItem: Label {
            wrapMode: Text.Wrap
            text: qsTr("The previewed files will be created together. Existing files and folders are never replaced.")
            LayoutMirroring.enabled: win.rightToLeft
        }
        onAccepted: templates.create()
    }
    Dialog {
        id: help; objectName: "templateHelp"
        anchors.centerIn: Overlay.overlay; modal: true; focus: true
        title: qsTr("Using file templates")
        width: Math.min(620, win.width - 48)
        standardButtons: Dialog.Close
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.radius }
        contentItem: Label {
            wrapMode: Text.Wrap; textFormat: Text.PlainText
            text: qsTr("Choose a template, enter the full output name, and select a destination. Preview, inspect the files, then create.\n\n{{name}} uses the output name; {{date}} uses the preview date (YYYY-MM-DD). These values are frozen in the preview.\n\nCustom templates are JSON data files in the template folder. Add or edit a file, then Reload. See docs/file-templates.md for the format. Scripts are never run.\n\nEach template creates one new file or folder. Limits: 256 entries and 4 MiB of text. Files are private to your user; no executable permissions are copied.")
            LayoutMirroring.enabled: win.rightToLeft
        }
    }
}
