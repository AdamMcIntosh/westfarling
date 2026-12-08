import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1040
    height: 740
    minimumWidth: 760
    minimumHeight: 580
    visible: true
    title: qsTr("Beaver — File Templates")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property url folder: typeof initialTemplateFolder !== "undefined" ? initialTemplateFolder : ""

    function preview() {
        templates.preview(choice.currentIndex, folder, outputName.text)
    }

    onClosing: function(close) {
        if (templates.busy) {
            close.accepted = false
            templates.cancel()
        }
    }

    Component.onCompleted: templates.reload()

    Connections {
        target: templatePicker
        function onSelected(urls) {
            if (urls.length) {
                win.folder = urls[0]
                templates.invalidate()
            }
        }
    }

    Shortcut { sequence: "Ctrl+Return"; enabled: !templates.busy && !confirmation.opened && !help.opened; onActivated: win.preview() }
    Shortcut { sequence: "Ctrl+S"; enabled: templates.canCreate && !confirmation.opened && !help.opened; onActivated: confirmation.open() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Escape"; enabled: !confirmation.opened && !help.opened; onActivated: { if (templates.busy) templates.cancel(); else win.close() } }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            WfTopBar {
                iconName: "file"
                title: qsTr("Beaver")

                WfComboBox {
                    id: choice
                    objectName: "templateChoice"
                    Layout.preferredWidth: 210
                    textRole: "name"
                    model: templates.catalog
                    enabled: !templates.busy
                    onCurrentIndexChanged: templates.invalidate()
                }

                WfButton {
                    iconName: "refresh"
                    subtle: true
                    compact: true
                    tooltipText: qsTr("Reload")
                    enabled: !templates.busy
                    onClicked: templates.reload()
                }

                WfButton {
                    iconName: "folder"
                    text: qsTr("Custom templates…")
                    onClicked: templates.openCatalog()
                }

                Item { Layout.fillWidth: true }

                WfButton {
                    objectName: "templatePreview"
                    iconName: "eye"
                    text: qsTr("Preview")
                    shortcutHint: "Ctrl+Enter"
                    primary: !templates.canCreate
                    enabled: !templates.busy
                    onClicked: win.preview()
                }

                WfButton {
                    objectName: "templateCreate"
                    iconName: "plus"
                    text: qsTr("Create…")
                    shortcutHint: "Ctrl+S"
                    primary: templates.canCreate
                    enabled: templates.canCreate
                    onClicked: confirmation.open()
                }

                WfButton {
                    visible: templates.busy
                    iconName: "stop"
                    danger: true
                    text: qsTr("Cancel")
                    onClicked: templates.cancel()
                }

                WfButton {
                    iconName: "help"
                    subtle: true
                    tooltipText: qsTr("Keyboard shortcuts")
                    shortcutHint: "F1"
                    onClicked: help.opened ? help.close() : help.open()
                }
            }

            // Target name and destination bar.
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: destRow.implicitHeight + 20
                color: theme.background

                ColumnLayout {
                    id: destRow
                    anchors.fill: parent
                    anchors.margins: 10
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    spacing: 6
                    enabled: !templates.busy

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        WfTextField {
                            id: outputName
                            objectName: "templateName"
                            Layout.fillWidth: true
                            placeholderText: qsTr("New name, including extension for files")
                            onTextChanged: templates.invalidate()
                            Accessible.name: placeholderText
                        }

                        WfButton {
                            iconName: "folder"
                            text: qsTr("Destination folder…")
                            onClicked: templatePicker.openFolder()
                        }
                    }

                    Label {
                        text: win.folder.toString() || qsTr("Choose an output folder before previewing.")
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        color: theme.foreground
                        opacity: 0.62
                        Layout.fillWidth: true
                        elide: Text.ElideMiddle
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

            WfStageBackdrop {
                Layout.fillWidth: true
                Layout.fillHeight: true

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 14

                    WfCard {
                        Layout.preferredWidth: 280
                        Layout.fillHeight: true
                        color: theme.background

                        ListView {
                            id: entries
                            objectName: "templateEntries"
                            anchors.fill: parent
                            anchors.margins: 8
                            clip: true
                            spacing: 4
                            model: templates.rows
                            currentIndex: count ? 0 : -1
                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                            delegate: Rectangle {
                                id: entRow
                                required property var modelData
                                required property int index
                                readonly property bool selected: ListView.isCurrentItem
                                width: ListView.view.width
                                height: 38
                                radius: Math.min(4, theme.radius)
                                color: entRow.selected
                                    ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                                    : (entMouse.containsMouse ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) : "transparent")
                                border.width: entRow.selected ? 1 : 0
                                border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.42)

                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    spacing: 8

                                    WfIcon {
                                        name: entRow.modelData.directory ? "folder" : "file"
                                        size: 14
                                        color: entRow.selected ? theme.accent : theme.foreground
                                        opacity: entRow.selected ? 1.0 : 0.68
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: entRow.modelData.path + (entRow.modelData.directory ? "/" : "")
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        color: theme.foreground
                                        elide: Text.ElideMiddle
                                    }
                                }

                                MouseArea {
                                    id: entMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: entries.currentIndex = entRow.index
                                }
                            }
                        }

                        Label {
                            anchors.centerIn: parent
                            width: parent.width - 32
                            visible: entries.count === 0
                            text: qsTr("Preview to see what will be created.")
                            textFormat: Text.PlainText
                            font.pixelSize: 13
                            color: theme.foreground
                            opacity: 0.56
                            wrapMode: Text.Wrap
                            horizontalAlignment: Text.AlignHCenter
                        }
                    }

                    WfCard {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: theme.background

                        ScrollView {
                            anchors.fill: parent
                            clip: true

                            TextArea {
                                objectName: "templateContent"
                                leftPadding: 14
                                rightPadding: 14
                                topPadding: 12
                                bottomPadding: 12
                                readOnly: true
                                selectByMouse: true
                                color: theme.foreground
                                selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                selectedTextColor: theme.foreground
                                font.pixelSize: 13
                                text: entries.currentIndex >= 0 && entries.currentIndex < templates.rows.length
                                    ? (templates.rows[entries.currentIndex].directory ? qsTr("Folder") : templates.rows[entries.currentIndex].content)
                                    : ""
                                textFormat: TextEdit.PlainText
                                wrapMode: TextEdit.WrapAnywhere
                                background: null
                                Accessible.name: qsTr("Content preview")
                            }
                        }
                    }
                }
            }

            WfStatusBar {
                statusText: templates.busy ? qsTr("Working…") : (templates.canCreate ? qsTr("Ready") : qsTr("Idle"))
                statusTone: templates.canCreate ? "active" : "idle"
                message: templates.message
            }
        }
    }

    WfDialog {
        id: confirmation
        objectName: "templateConfirm"
        title: qsTr("Create from this preview?")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            color: theme.foreground
            text: qsTr("The previewed files will be created together. Existing files and folders are never replaced.")
            LayoutMirroring.enabled: win.rightToLeft
        }
        onAccepted: templates.create()
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rightToLeft
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    WfHelpOverlay {
        id: help
        objectName: "templateHelp"
        rtl: win.rightToLeft
        heading: qsTr("Beaver shortcuts")
        summary: qsTr("Create new files or folders from JSON templates ({{name}} and {{date}} tokens). Existing paths are never overwritten and scripts are never executed.")
        shortcuts: [
            { keys: "Ctrl+Enter", action: qsTr("Preview") },
            { keys: "Ctrl+S", action: qsTr("Create…") },
            { keys: "F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Escape", action: qsTr("Close") }
        ]
    }
}
