import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQml.Models

ApplicationWindow {
    id: win
    width: 1120
    height: 780
    minimumWidth: 840
    minimumHeight: 620
    visible: true
    title: qsTr("Woodpecker — Registry Preview")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property int tabIndex: 0
    property bool exportingJson: false

    Component.onCompleted: {
        if (initialRegistryFile.toString().length > 0)
            registryPreview.load(initialRegistryFile)
    }
    onClosing: function(event) {
        if (registryPreview.busy)
            event.accepted = false
    }

    Connections { target: registryPicker; function onSelected(urls) { if (urls.length) registryPreview.load(urls[0]) } }
    Connections { target: registryExportPicker; function onSelected(urls) { if (urls.length) registryPreview.exportSnapshot(urls[0], win.exportingJson) } }
    Connections {
        target: registryPreview
        function onLoaded() {
            tree.expandRecursively(-1, 2)
            valuesList.currentIndex = -1
        }
    }

    Shortcut { sequence: "Ctrl+O"; enabled: !registryPreview.busy && !help.opened; onActivated: registryPicker.openFile() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+1"; onActivated: win.tabIndex = 0 }
    Shortcut { sequence: "Ctrl+2"; onActivated: win.tabIndex = 1 }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.opened ? help.close() : help.open() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            WfTopBar {
                iconName: "file"
                title: qsTr("Woodpecker")

                WfButton {
                    iconName: "folder"
                    text: qsTr("Open file")
                    shortcutHint: "Ctrl+O"
                    primary: !registryPreview.valid
                    enabled: !registryPreview.busy
                    onClicked: registryPicker.openFile()
                }

                WfToolGroup {
                    WfButton { compact: true; subtle: true; text: qsTr("Registry tree"); selected: win.tabIndex === 0; shortcutHint: "Ctrl+1"; onClicked: win.tabIndex = 0 }
                    WfButton { compact: true; subtle: true; text: qsTr("Source text"); selected: win.tabIndex === 1; shortcutHint: "Ctrl+2"; onClicked: win.tabIndex = 1 }
                }

                Item { Layout.fillWidth: true }

                WfButton {
                    iconName: "save"
                    compact: true
                    text: qsTr("Export JSON")
                    enabled: registryPreview.valid && !registryPreview.busy
                    onClicked: {
                        win.exportingJson = true
                        registryExportPicker.openFolder()
                    }
                }

                WfButton {
                    iconName: "save"
                    compact: true
                    text: qsTr("Export .reg copy")
                    enabled: registryPreview.valid && !registryPreview.busy
                    onClicked: {
                        win.exportingJson = false
                        registryExportPicker.openFolder()
                    }
                }

                WfButton {
                    iconName: "help"
                    subtle: true
                    compact: true
                    tooltipText: qsTr("Keyboard shortcuts")
                    shortcutHint: "F1"
                    onClicked: help.opened ? help.close() : help.open()
                }
            }

            WfStageBackdrop {
                Layout.fillWidth: true
                Layout.fillHeight: true

                StackLayout {
                    anchors.fill: parent
                    currentIndex: win.tabIndex

                    // Tab 0: Registry tree & value inspector.
                    Item {
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 16
                            spacing: 14

                            WfCard {
                                Layout.preferredWidth: 350
                                Layout.fillHeight: true
                                color: theme.background

                                TreeView {
                                    id: tree
                                    objectName: "registryTree"
                                    anchors.fill: parent
                                    anchors.margins: 6
                                    clip: true
                                    model: registryPreview.treeModel
                                    selectionModel: ItemSelectionModel {
                                        model: registryPreview.treeModel
                                        onCurrentIndexChanged: registryPreview.selectKey(currentIndex)
                                    }
                                    delegate: TreeViewDelegate {
                                        id: keyDelegate
                                        contentItem: Label {
                                            text: keyDelegate.model.display
                                            color: keyDelegate.highlighted ? theme.accentForeground : theme.foreground
                                            textFormat: Text.PlainText
                                            font.pixelSize: 13
                                            elide: Text.ElideRight
                                            verticalAlignment: Text.AlignVCenter
                                        }
                                    }
                                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
                                    ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                spacing: 12

                                WfCard {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 220
                                    color: theme.background

                                    ColumnLayout {
                                        anchors.fill: parent
                                        spacing: 0

                                        Rectangle {
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: 38
                                            color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.03)

                                            RowLayout {
                                                anchors.fill: parent
                                                anchors.leftMargin: 12
                                                anchors.rightMargin: 12
                                                spacing: 8

                                                Label {
                                                    Layout.fillWidth: true
                                                    maximumLineCount: 1
                                                    elide: Text.ElideMiddle
                                                    textFormat: Text.PlainText
                                                    font.pixelSize: 12
                                                    font.weight: Font.DemiBold
                                                    color: theme.foreground
                                                    text: registryPreview.selectedPath.length
                                                        ? registryPreview.selectedPath
                                                        : qsTr("Select a key to inspect its actions.")
                                                }

                                                WfButton {
                                                    iconName: "copy"
                                                    compact: true
                                                    subtle: true
                                                    text: qsTr("Copy path")
                                                    enabled: registryPreview.selectedPath.length > 0
                                                    onClicked: registryPreview.copyPath()
                                                }
                                            }

                                            Rectangle {
                                                anchors.left: parent.left
                                                anchors.right: parent.right
                                                anchors.bottom: parent.bottom
                                                height: 1
                                                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08)
                                            }
                                        }

                                        ListView {
                                            id: valuesList
                                            objectName: "registryValues"
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            Layout.margins: 6
                                            clip: true
                                            spacing: 3
                                            model: registryPreview.values
                                            currentIndex: -1
                                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                                            delegate: Rectangle {
                                                id: valRow
                                                required property var modelData
                                                required property int index
                                                readonly property bool selected: ListView.isCurrentItem
                                                width: ListView.view.width
                                                height: 32
                                                radius: Math.min(4, theme.radius)
                                                color: valRow.selected
                                                    ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                                                    : (valMouse.containsMouse ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) : "transparent")

                                                Label {
                                                    anchors.fill: parent
                                                    anchors.leftMargin: 10
                                                    anchors.rightMargin: 10
                                                    verticalAlignment: Text.AlignVCenter
                                                    textFormat: Text.PlainText
                                                    font.pixelSize: 12
                                                    color: theme.foreground
                                                    elide: Text.ElideRight
                                                    text: qsTr("Line %1 · %2 · %3")
                                                        .arg(valRow.modelData.line)
                                                        .arg(valRow.modelData.type)
                                                        .arg(valRow.modelData.delete
                                                            ? qsTr("Delete")
                                                            : (valRow.modelData.type === "KEY"
                                                                ? qsTr("Open/create key")
                                                                : (valRow.modelData.default ? qsTr("(Default)") : valRow.modelData.name)))
                                                }

                                                MouseArea {
                                                    id: valMouse
                                                    anchors.fill: parent
                                                    hoverEnabled: true
                                                    cursorShape: Qt.PointingHandCursor
                                                    onClicked: valuesList.currentIndex = valRow.index
                                                }
                                            }
                                        }
                                    }
                                }

                                WfCard {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    color: theme.background

                                    ColumnLayout {
                                        anchors.fill: parent
                                        spacing: 0

                                        Rectangle {
                                            Layout.fillWidth: true
                                            Layout.preferredHeight: 32
                                            color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.03)

                                            Label {
                                                anchors.fill: parent
                                                anchors.leftMargin: 12
                                                anchors.rightMargin: 12
                                                verticalAlignment: Text.AlignVCenter
                                                text: qsTr("Value preview (long values are shortened; exports retain all bytes)")
                                                textFormat: Text.PlainText
                                                font.pixelSize: 11
                                                color: theme.foreground
                                                opacity: 0.65
                                                elide: Text.ElideRight
                                            }

                                            Rectangle {
                                                anchors.left: parent.left
                                                anchors.right: parent.right
                                                anchors.bottom: parent.bottom
                                                height: 1
                                                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.08)
                                            }
                                        }

                                        ScrollView {
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            contentWidth: availableWidth
                                            clip: true

                                            TextArea {
                                                leftPadding: 12
                                                rightPadding: 12
                                                topPadding: 10
                                                bottomPadding: 10
                                                readOnly: true
                                                selectByMouse: true
                                                textFormat: TextEdit.PlainText
                                                wrapMode: TextEdit.Wrap
                                                color: theme.foreground
                                                font.family: "monospace"
                                                font.pixelSize: 12
                                                background: null
                                                text: valuesList.currentIndex >= 0 && valuesList.currentIndex < registryPreview.values.length
                                                    ? registryPreview.values[valuesList.currentIndex].preview
                                                    : ""
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Tab 1: Raw .reg source text.
                    Item {
                        WfCard {
                            anchors.fill: parent
                            anchors.margins: 16
                            color: theme.background

                            ScrollView {
                                anchors.fill: parent
                                clip: true

                                TextArea {
                                    leftPadding: 14
                                    rightPadding: 14
                                    topPadding: 12
                                    bottomPadding: 12
                                    text: registryPreview.sourceText
                                    readOnly: true
                                    selectByMouse: true
                                    color: theme.foreground
                                    textFormat: TextEdit.PlainText
                                    wrapMode: TextEdit.NoWrap
                                    font.family: "monospace"
                                    font.pixelSize: 12
                                    background: null
                                }
                            }
                        }
                    }
                }
            }

            WfStatusBar {
                statusText: registryPreview.busy ? qsTr("Working…") : (registryPreview.valid ? qsTr("Ready") : qsTr("Idle"))
                statusTone: registryPreview.warnings.length > 0 ? "warning" : (registryPreview.valid ? "active" : "idle")
                metaText: registryPreview.fileName.length > 0
                    ? qsTr("%1 sections · %2 values · %3 deletion actions")
                        .arg(registryPreview.sectionCount)
                        .arg(registryPreview.valueCount)
                        .arg(registryPreview.deletionCount)
                    : ""
                message: registryPreview.warnings.length > 0
                    ? registryPreview.warnings[0]
                    : (registryPreview.message.length > 0 ? registryPreview.message : registryPreview.fileName)

                WfButton {
                    visible: registryPreview.cancellable
                    iconName: "stop"
                    compact: true
                    danger: true
                    text: qsTr("Cancel loading")
                    onClicked: registryPreview.cancel()
                }
            }
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rightToLeft
        heading: qsTr("Woodpecker shortcuts")
        summary: qsTr("Read-only preview and JSON/.reg snapshot exporter for Windows .reg files (UTF-8 and BOM-marked UTF-16). Nothing is imported into Linux, Wine, or Windows.")
        shortcuts: [
            { keys: "Ctrl+O", action: qsTr("Open file") },
            { keys: "Ctrl+1 / Ctrl+2", action: qsTr("Switch section") },
            { keys: "F1 / Ctrl+?", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Ctrl+W / Ctrl+Q", action: qsTr("Close") }
        ]
    }
}
