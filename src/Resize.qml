import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1080
    height: 780
    minimumWidth: 820
    minimumHeight: 620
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

    function preview() {
        resizer.preview(files, folder, targetWidth.value, targetHeight.value, mode.currentIndex === 1, format.currentIndex === 0 ? "png" : "jpeg", quality.value)
    }
    function selectFiles(urls) {
        files = urls
        resizer.invalidate()
    }
    function selectFolder(urls) {
        if (urls.length) {
            folder = urls[0]
            resizer.invalidate()
        }
    }

    onClosing: function(close) {
        if (resizer.busy) {
            close.accepted = false
            resizer.cancel()
        }
    }

    Connections { target: imagePicker; function onSelected(urls) { win.selectFiles(urls) } }
    Connections { target: outputPicker; function onSelected(urls) { win.selectFolder(urls) } }

    Shortcut { sequence: "Ctrl+O"; enabled: !resizer.busy && !exportDialog.opened && !help.opened; onActivated: imagePicker.openImages() }
    Shortcut { sequence: "Ctrl+Return"; enabled: !resizer.busy && !exportDialog.opened && !help.opened; onActivated: win.preview() }
    Shortcut { sequence: "Ctrl+S"; enabled: resizer.canExport && !exportDialog.opened && !help.opened; onActivated: exportDialog.open() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.opened ? help.close() : help.open() }

    DropArea {
        anchors.fill: parent
        enabled: !resizer.busy
        onDropped: function(drop) {
            if (drop.hasUrls)
                win.selectFiles(drop.urls)
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            WfTopBar {
                iconName: "image"
                title: qsTr("Pufferfish")

                WfButton {
                    iconName: "image"
                    text: qsTr("Select images…")
                    shortcutHint: "Ctrl+O"
                    primary: win.files.length === 0
                    enabled: !resizer.busy
                    onClicked: imagePicker.openImages()
                }

                WfButton {
                    iconName: "folder"
                    text: qsTr("Output folder…")
                    enabled: !resizer.busy
                    onClicked: outputPicker.openFolder()
                }

                Item { Layout.fillWidth: true }

                WfButton {
                    objectName: "resizePreview"
                    iconName: "eye"
                    text: qsTr("Preview")
                    shortcutHint: "Ctrl+Enter"
                    primary: win.files.length > 0 && !resizer.canExport
                    enabled: !resizer.busy
                    onClicked: win.preview()
                }

                WfButton {
                    objectName: "resizeExport"
                    iconName: "save"
                    text: qsTr("Export copies…")
                    shortcutHint: "Ctrl+S"
                    primary: resizer.canExport
                    enabled: resizer.canExport
                    onClicked: exportDialog.open()
                }

                WfButton {
                    visible: resizer.busy
                    iconName: "stop"
                    danger: true
                    text: qsTr("Cancel")
                    onClicked: resizer.cancel()
                }

                WfButton {
                    iconName: "help"
                    subtle: true
                    tooltipText: qsTr("Keyboard shortcuts")
                    shortcutHint: "F1"
                    onClicked: help.opened ? help.close() : help.open()
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // Left studio configuration rail.
                Rectangle {
                    Layout.preferredWidth: 300
                    Layout.fillHeight: true
                    color: theme.background

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 12

                        WfCard {
                            Layout.fillWidth: true
                            implicitHeight: destCol.implicitHeight + 22

                            ColumnLayout {
                                id: destCol
                                anchors.fill: parent
                                anchors.margins: 11
                                spacing: 4

                                Label {
                                    text: qsTr("Selected: %1 — or drop images here").arg(win.files.length)
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                    Layout.fillWidth: true
                                    wrapMode: Text.Wrap
                                }

                                Label {
                                    text: win.folder.toString() || qsTr("Choose an output folder before previewing.")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    color: theme.foreground
                                    opacity: 0.65
                                    Layout.fillWidth: true
                                    wrapMode: Text.WrapAnywhere
                                }
                            }
                        }

                        GridLayout {
                            columns: 2
                            columnSpacing: 10
                            rowSpacing: 6
                            Layout.fillWidth: true
                            enabled: !resizer.busy

                            Label { text: qsTr("Width (px)"); textFormat: Text.PlainText; font.pixelSize: 12; opacity: 0.75; color: theme.foreground }
                            Label { text: qsTr("Height (px)"); textFormat: Text.PlainText; font.pixelSize: 12; opacity: 0.75; color: theme.foreground }

                            WfSpinBox {
                                id: targetWidth
                                objectName: "resizeWidth"
                                from: 1
                                to: 16384
                                value: 1280
                                Layout.fillWidth: true
                                onValueChanged: resizer.invalidate()
                            }

                            WfSpinBox {
                                id: targetHeight
                                objectName: "resizeHeight"
                                from: 1
                                to: 16384
                                value: 720
                                Layout.fillWidth: true
                                onValueChanged: resizer.invalidate()
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            enabled: !resizer.busy

                            Label { text: qsTr("Resize mode"); textFormat: Text.PlainText; font.pixelSize: 12; opacity: 0.75; color: theme.foreground }
                            WfComboBox {
                                id: mode
                                objectName: "resizeMode"
                                model: [qsTr("Fit inside"), qsTr("Fill / center crop")]
                                Layout.fillWidth: true
                                onCurrentIndexChanged: resizer.invalidate()
                            }

                            Label {
                                text: mode.currentIndex === 0
                                    ? qsTr("Fit keeps the whole image within these bounds. Smaller images are enlarged.")
                                    : qsTr("Fill crops the center to exactly these dimensions. Smaller images are enlarged.")
                                textFormat: Text.PlainText
                                font.pixelSize: 12
                                color: theme.foreground
                                opacity: 0.62
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                            }

                            Label { text: qsTr("Output format"); textFormat: Text.PlainText; font.pixelSize: 12; opacity: 0.75; color: theme.foreground; Layout.topMargin: 4 }
                            WfComboBox {
                                id: format
                                objectName: "resizeFormat"
                                model: ["PNG", "JPEG"]
                                Layout.fillWidth: true
                                onCurrentIndexChanged: resizer.invalidate()
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            visible: format.currentIndex === 1
                            enabled: !resizer.busy

                            RowLayout {
                                Layout.fillWidth: true
                                Label { text: qsTr("JPEG quality"); textFormat: Text.PlainText; font.pixelSize: 12; opacity: 0.75; color: theme.foreground; Layout.fillWidth: true }
                                WfSpinBox {
                                    id: quality
                                    from: 1
                                    to: 100
                                    value: 90
                                    onValueChanged: resizer.invalidate()
                                }
                            }

                            Label {
                                text: qsTr("Transparency becomes white in JPEG.")
                                textFormat: Text.PlainText
                                font.pixelSize: 12
                                color: theme.foreground
                                opacity: 0.6
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                            }
                        }

                        Item { Layout.fillHeight: true }
                    }

                    Rectangle {
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.right: parent.right
                        width: 1
                        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.09)
                    }
                }

                // Right preview stage.
                WfStageBackdrop {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ListView {
                        id: list
                        objectName: "resizeList"
                        anchors.fill: parent
                        anchors.margins: 16
                        clip: true
                        spacing: 10
                        visible: list.count > 0
                        model: resizer.rows
                        ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                        delegate: WfCard {
                            id: rowCard
                            required property var modelData
                            width: ListView.view.width
                            implicitHeight: Math.max(118, metaCol.implicitHeight + 24)
                            accented: !!rowCard.modelData.saved

                            RowLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 16

                                Rectangle {
                                    Layout.preferredWidth: 148
                                    Layout.preferredHeight: 96
                                    radius: Math.min(4, theme.radius)
                                    color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.06)
                                    border.width: 1
                                    border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)

                                    Image {
                                        anchors.fill: parent
                                        anchors.margins: 4
                                        source: rowCard.modelData.thumbnail
                                        fillMode: Image.PreserveAspectFit
                                        asynchronous: true
                                    }
                                }

                                ColumnLayout {
                                    id: metaCol
                                    Layout.fillWidth: true
                                    spacing: 4

                                    Label {
                                        text: qsTr("%1 × %2 → %3 × %4 px")
                                            .arg(rowCard.modelData.sourceWidth)
                                            .arg(rowCard.modelData.sourceHeight)
                                            .arg(rowCard.modelData.width)
                                            .arg(rowCard.modelData.height)
                                        textFormat: Text.PlainText
                                        font.pixelSize: 14
                                        font.weight: Font.DemiBold
                                        color: theme.foreground
                                    }

                                    Label {
                                        text: rowCard.modelData.input
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        color: theme.foreground
                                        opacity: 0.62
                                        Layout.fillWidth: true
                                        wrapMode: Text.WrapAnywhere
                                    }

                                    Label {
                                        text: rowCard.modelData.output
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        color: theme.foreground
                                        opacity: 0.88
                                        Layout.fillWidth: true
                                        wrapMode: Text.WrapAnywhere
                                    }

                                    Label {
                                        visible: text.length > 0
                                        text: rowCard.modelData.issue
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        color: theme.colors.red || "#ef4444"
                                        Layout.fillWidth: true
                                        wrapMode: Text.Wrap
                                    }

                                    Label {
                                        visible: !!rowCard.modelData.saved
                                        text: qsTr("Saved")
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        font.weight: Font.DemiBold
                                        color: theme.accent
                                    }
                                }
                            }
                        }
                    }

                    Item {
                        anchors.fill: parent
                        visible: list.count === 0

                        ColumnLayout {
                            anchors.centerIn: parent
                            width: Math.min(480, parent.width - 48)
                            spacing: 12

                            Rectangle {
                                Layout.alignment: Qt.AlignHCenter
                                Layout.preferredWidth: 48
                                Layout.preferredHeight: 48
                                radius: Math.min(6, theme.radius)
                                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                                border.width: 1
                                border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.32)

                                WfIcon {
                                    anchors.centerIn: parent
                                    name: "image"
                                    size: 22
                                    color: theme.accent
                                }
                            }

                            Label {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: qsTr("Batch resize image copies")
                                textFormat: Text.PlainText
                                font.pixelSize: 20
                                font.weight: Font.DemiBold
                                color: theme.foreground
                                wrapMode: Text.Wrap
                            }

                            Label {
                                Layout.fillWidth: true
                                horizontalAlignment: Text.AlignHCenter
                                text: qsTr("Select images and an output folder, then preview the resized copies. Originals are never overwritten.")
                                textFormat: Text.PlainText
                                font.pixelSize: 13
                                lineHeight: 1.25
                                color: theme.foreground
                                opacity: 0.66
                                wrapMode: Text.Wrap
                            }

                            RowLayout {
                                Layout.alignment: Qt.AlignHCenter
                                Layout.topMargin: 4
                                spacing: 10

                                WfButton {
                                    iconName: "image"
                                    text: qsTr("Select images…")
                                    primary: true
                                    enabled: !resizer.busy
                                    onClicked: imagePicker.openImages()
                                }

                                WfButton {
                                    iconName: "folder"
                                    text: qsTr("Output folder…")
                                    enabled: !resizer.busy
                                    onClicked: outputPicker.openFolder()
                                }
                            }
                        }
                    }
                }
            }

            WfStatusBar {
                statusText: resizer.busy ? qsTr("Processed: %1").arg(resizer.progress) : (resizer.canExport ? qsTr("Ready") : qsTr("Idle"))
                statusTone: resizer.canExport ? "active" : "idle"
                messageObjectName: "resizeMessage"
                message: resizer.message
            }
        }
    }

    WfDialog {
        id: exportDialog
        objectName: "resizeConfirm"
        title: qsTr("Export these copies?")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            text: qsTr("Write new files to the previewed paths. Existing files are never overwritten. If canceled or interrupted, completed copies remain in the output folder.")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rightToLeft
        }
        onAccepted: resizer.exportImages()
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rightToLeft
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    WfHelpOverlay {
        id: help
        objectName: "resizeHelp"
        rtl: win.rightToLeft
        heading: qsTr("Pufferfish shortcuts")
        summary: qsTr("Batch resize up to 500 static PNG, JPEG, or BMP images (up to 32 MP / 256 MiB each) into a target folder without touching originals. Fit preserves the full image; Fill center-crops.")
        shortcuts: [
            { keys: "Ctrl+O", action: qsTr("Select images…") },
            { keys: "Ctrl+Enter", action: qsTr("Preview") },
            { keys: "Ctrl+S", action: qsTr("Export copies…") },
            { keys: "F1 / Ctrl+?", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Ctrl+W", action: qsTr("Close") }
        ]
    }
}
