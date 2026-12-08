import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 960
    height: 680
    minimumWidth: 700
    minimumHeight: 500
    visible: true
    title: qsTr("Raven — Text Extractor")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    readonly property bool compactBar: win.width < 880
    readonly property bool busy: textExtractor.busy || ocrCapture.busy

    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    Component.onCompleted: {
        if (textExtractor.installedLanguages.length === 0 && !textExtractor.busy)
            textExtractor.refreshLanguages()
        if (initialOcrFile.toString().length > 0)
            Qt.callLater(function() { textExtractor.extractFromUrl(initialOcrFile) })
    }

    onClosing: function(event) {
        if (win.busy) {
            event.accepted = false
            ocrCapture.cancel()
            textExtractor.cancel()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        WfTopBar {
            iconName: "ocr"
            title: win.compactBar ? "" : qsTr("Raven")

            WfButton {
                objectName: "captureOcrButton"
                iconName: "capture"
                text: qsTr("Capture screenshot")
                primary: textExtractor.text.length === 0
                enabled: !win.busy && textExtractor.ocrReady
                onClicked: ocrCapture.capture()
            }

            WfButton {
                objectName: "openOcrImageButton"
                iconName: "image"
                text: win.compactBar ? "" : qsTr("Open image")
                tooltipText: qsTr("Open image")
                shortcutHint: "Ctrl+O"
                enabled: !win.busy && textExtractor.ocrReady
                onClicked: ocrPicker.openFile()
            }

            WfButton {
                objectName: "quickRegionButton"
                iconName: "ocr"
                text: win.compactBar ? "" : qsTr("Quick region to clipboard")
                tooltipText: qsTr("Quick region to clipboard")
                enabled: !win.busy
                onClicked: textExtractor.launchDesktopCapture()
            }

            Item { Layout.fillWidth: true }

            WfComboBox {
                id: langCombo
                objectName: "ocrLangCombo"
                Layout.preferredWidth: 136
                enabled: !win.busy && textExtractor.installedLanguages.length > 0
                model: {
                    var list = textExtractor.installedLanguages.slice()
                    if (textExtractor.language.length > 0 && list.indexOf(textExtractor.language) < 0)
                        list.unshift(textExtractor.language)
                    return list
                }
                currentIndex: Math.max(0, model.indexOf(textExtractor.language))
                onActivated: textExtractor.language = currentText
            }

            WfButton {
                objectName: "refreshOcrLangsButton"
                iconName: "refresh"
                subtle: true
                compact: true
                tooltipText: qsTr("Check OCR languages")
                enabled: !win.busy
                onClicked: textExtractor.refreshLanguages()
            }

            WfButton {
                objectName: "ocrHelpButton"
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

            WfCard {
                anchors.fill: parent
                anchors.margins: 16
                color: theme.background

                ColumnLayout {
                    anchors.fill: parent
                    spacing: 0

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 34
                        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.03)

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 8

                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                font.pixelSize: 12
                                color: textExtractor.ocrReady ? theme.foreground : (theme.colors.red || "#ef4444")
                                opacity: textExtractor.ocrReady ? 0.65 : 0.95
                                elide: Text.ElideRight
                                text: textExtractor.installedLanguages.length === 0
                                    ? qsTr("Installed Tesseract languages: none detected")
                                    : qsTr("Installed Tesseract languages: %1").arg(textExtractor.installedLanguages.join(", "))
                            }

                            Label {
                                visible: textExtractor.sourceLabel.length > 0
                                text: qsTr("Source: %1").arg(textExtractor.sourceLabel)
                                textFormat: Text.PlainText
                                font.pixelSize: 12
                                color: theme.foreground
                                opacity: 0.6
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

                    ScrollView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true

                        TextArea {
                            id: editor
                            objectName: "ocrEditor"
                            leftPadding: 14
                            rightPadding: 14
                            topPadding: 12
                            bottomPadding: 12
                            text: textExtractor.text
                            placeholderText: qsTr("Recognized text appears here so you can review or edit it before copying.")
                            placeholderTextColor: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.42)
                            wrapMode: TextEdit.Wrap
                            selectByMouse: true
                            color: theme.foreground
                            selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                            selectedTextColor: theme.foreground
                            font.pixelSize: 14
                            background: null
                            onTextEdited: textExtractor.text = text
                        }
                    }
                }
            }
        }

        WfStatusBar {
            statusText: win.busy ? qsTr("Working…") : (textExtractor.ocrReady ? qsTr("Ready") : qsTr("Unavailable"))
            statusTone: !textExtractor.ocrReady ? "error" : (textExtractor.text.length > 0 ? "active" : "idle")
            message: textExtractor.message

            WfButton {
                visible: win.busy
                iconName: "stop"
                compact: true
                danger: true
                text: qsTr("Cancel")
                onClicked: {
                    ocrCapture.cancel()
                    textExtractor.cancel()
                }
            }

            WfButton {
                objectName: "clearOcrButton"
                iconName: "clear"
                compact: true
                subtle: true
                danger: true
                text: qsTr("Clear text")
                enabled: textExtractor.text.length > 0 && !win.busy
                onClicked: textExtractor.clearText()
            }

            WfButton {
                objectName: "copyOcrButton"
                iconName: "copy"
                compact: true
                primary: true
                text: qsTr("Copy text")
                shortcutHint: "Ctrl+Shift+C"
                enabled: textExtractor.text.length > 0 && !win.busy
                onClicked: textExtractor.copyText()
            }
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rtl
        heading: qsTr("Raven shortcuts")
        summary: qsTr("Extract text from a portal screenshot or local image into an editable buffer with Tesseract OCR before copying, or run Omarchy's quick frozen-screen region selector directly to the clipboard.")
        shortcuts: [
            { keys: "Ctrl+O", action: qsTr("Open image") },
            { keys: "Ctrl+Shift+C", action: qsTr("Copy text") },
            { keys: "F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Escape / Ctrl+W", action: qsTr("Close") }
        ]
    }

    Shortcut { sequence: "Ctrl+O"; enabled: !win.busy && textExtractor.ocrReady && !help.opened; onActivated: ocrPicker.openFile() }
    Shortcut { sequence: "Ctrl+Shift+C"; enabled: textExtractor.text.length > 0 && !win.busy && !help.opened; onActivated: textExtractor.copyText() }
    Shortcut { sequence: "Ctrl+W"; enabled: !help.opened; onActivated: win.close() }
    Shortcut { sequence: "Escape"; enabled: !help.opened && !editor.activeFocus; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
}
