import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQml.Models

ApplicationWindow {
    id: win
    width: 1160; height: 800; minimumWidth: 900; minimumHeight: 650
    visible: true; title: qsTr("Woodpecker — Registry Preview"); color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property bool exportingJson: false
    Component.onCompleted: if(initialRegistryFile.toString().length>0)registryPreview.load(initialRegistryFile)
    onClosing: function(event){if(registryPreview.busy)event.accepted=false}
    Connections { target: registryPicker; function onSelected(urls){if(urls.length)registryPreview.load(urls[0])} }
    Connections { target: registryExportPicker; function onSelected(urls){if(urls.length)registryPreview.exportSnapshot(urls[0],win.exportingJson)} }
    Connections { target: registryPreview; function onLoaded(){tree.expandRecursively(-1,2);valuesList.currentIndex=-1} }
    Shortcut { sequence: "Ctrl+O"; enabled: !registryPreview.busy; onActivated: registryPicker.openFile() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+1"; onActivated: tabs.currentIndex=0 }
    Shortcut { sequence: "Ctrl+2"; onActivated: tabs.currentIndex=1 }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.open() }
    component ActionButton: Button { Material.roundedScale: theme.radius }
    component PlainLabel: Label { textFormat: Text.PlainText; wrapMode: Text.Wrap }
    Item {
        anchors.fill: parent; LayoutMirroring.enabled: win.rightToLeft; LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 24; spacing: 12
            RowLayout {
                PlainLabel { Layout.fillWidth: true; text: qsTr("Woodpecker — Registry Preview"); font.pixelSize: 24; font.bold: true }
                ActionButton { text: qsTr("Open file"); enabled: !registryPreview.busy; onClicked: registryPicker.openFile() }
                ActionButton { text: qsTr("Help"); onClicked: help.open() }
            }
            PlainLabel { Layout.fillWidth: true; text: qsTr("Inspect a Windows .reg file without applying it. Nothing is imported into Linux, Wine, or Windows.") }
            PlainLabel { Layout.fillWidth: true; text: registryPreview.fileName; elide: Text.ElideMiddle; maximumLineCount: 1 }
            RowLayout {
                PlainLabel { Layout.fillWidth: true; text: qsTr("%1 sections · %2 values · %3 deletion actions").arg(registryPreview.sectionCount).arg(registryPreview.valueCount).arg(registryPreview.deletionCount) }
                BusyIndicator { running: registryPreview.busy; visible: running; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
                ActionButton { text: qsTr("Cancel loading"); visible: registryPreview.cancellable; onClicked: registryPreview.cancel() }
            }
            TabBar { id: tabs; Layout.fillWidth: true; TabButton { text: qsTr("Registry tree") } TabButton { text: qsTr("Source text") } }
            StackLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; currentIndex: tabs.currentIndex
                RowLayout {
                    spacing: 20
                    TreeView {
                        id: tree; objectName: "registryTree"; Layout.preferredWidth: 360; Layout.fillHeight: true; clip: true
                        model: registryPreview.treeModel
                        selectionModel: ItemSelectionModel { model: registryPreview.treeModel; onCurrentIndexChanged: registryPreview.selectKey(currentIndex) }
                        delegate: TreeViewDelegate { id: keyDelegate; contentItem: Label { text: keyDelegate.model.display; color: keyDelegate.highlighted ? theme.accentForeground : theme.foreground; textFormat: Text.PlainText; elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter } }
                        ScrollBar.vertical: ScrollBar {}
                        ScrollBar.horizontal: ScrollBar {}
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        RowLayout {
                            PlainLabel { Layout.fillWidth: true; maximumLineCount: 2; elide: Text.ElideMiddle; text: registryPreview.selectedPath.length?registryPreview.selectedPath:qsTr("Select a key to inspect its actions.") }
                            ActionButton { text: qsTr("Copy path"); enabled: registryPreview.selectedPath.length>0; onClicked: registryPreview.copyPath() }
                        }
                        ListView {
                            id: valuesList; objectName: "registryValues"; Layout.fillWidth: true; Layout.preferredHeight: 180; clip: true
                            model: registryPreview.values; currentIndex: -1
                            delegate: ItemDelegate {
                                required property var modelData
                                required property int index
                                width: ListView.view.width; highlighted: ListView.isCurrentItem
                                contentItem: Label { textFormat: Text.PlainText; elide: Text.ElideRight; text: qsTr("Line %1 · %2 · %3").arg(modelData.line).arg(modelData.type).arg(modelData.delete?qsTr("Delete"):modelData.type==="KEY"?qsTr("Open/create key"):modelData.default?qsTr("(Default)"):modelData.name) }
                                onClicked: valuesList.currentIndex=index
                            }
                            ScrollBar.vertical: ScrollBar {}
                        }
                        PlainLabel { Layout.fillWidth: true; text: qsTr("Value preview (long values are shortened; exports retain all bytes)") }
                        ScrollView {
                            Layout.fillWidth: true; Layout.fillHeight: true; contentWidth: availableWidth
                            TextArea { readOnly: true; selectByMouse: true; textFormat: TextEdit.PlainText; wrapMode: TextEdit.Wrap; text: valuesList.currentIndex>=0 && valuesList.currentIndex<registryPreview.values.length ? registryPreview.values[valuesList.currentIndex].preview : "" }
                        }
                    }
                }
                ScrollView { Layout.fillWidth: true; Layout.fillHeight: true; clip: true; TextArea { text: registryPreview.sourceText; readOnly: true; selectByMouse: true; textFormat: TextEdit.PlainText; wrapMode: TextEdit.NoWrap; font.family: "monospace" } }
            }
            PlainLabel { Layout.fillWidth: true; text: registryPreview.message; visible: text.length>0 }
            PlainLabel { Layout.fillWidth: true; text: registryPreview.warnings.slice(0,3).join("\n"); visible: text.length>0 }
            RowLayout {
                PlainLabel { Layout.fillWidth: true; text: qsTr("Exports copy the loaded snapshot, including deletion directives. They do not modify the original.") }
                ActionButton { text: qsTr("Export JSON"); enabled: registryPreview.valid && !registryPreview.busy; onClicked:{win.exportingJson=true;registryExportPicker.openFolder()} }
                ActionButton { text: qsTr("Export .reg copy"); enabled: registryPreview.valid && !registryPreview.busy; onClicked:{win.exportingJson=false;registryExportPicker.openFolder()} }
            }
        }
    }
    Dialog {
        id: help; anchors.centerIn: Overlay.overlay; width: Math.min(760,win.width-48); modal: true; focus: true
        title: qsTr("Woodpecker shortcuts"); standardButtons: Dialog.Close; Material.roundedScale: theme.radius
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
        contentItem: PlainLabel { text: qsTr("Ctrl+O: open file\nCtrl+1 / Ctrl+2: tree / source\nCtrl+W / Ctrl+Q: close\nF1 / Ctrl+?: help\n\nExpand keys with the arrows. Select a key, then a value to inspect its data. Actions remain in source order; this is a file preview, not a simulation of the final registry. UTF-8 and BOM-marked UTF-16 are supported. REGEDIT4 is limited to ASCII. No registry changes or scripts are executed.") }
    }
}
