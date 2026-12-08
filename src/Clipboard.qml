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
    title: qsTr("Raccoon — Clipboard Tools")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property bool updatingSource: false
    property string sourceSnapshot: ""

    function syncSource() {
        if (updatingSource || sourceSnapshot === clipboardTools.source)
            return
        updatingSource = true
        sourceSnapshot = clipboardTools.source
        source.text = sourceSnapshot
        updatingSource = false
    }

    Connections { target: clipboardTools; function onChanged() { win.syncSource() } }
    Component.onCompleted: syncSource()

    property bool allowClose: false
    property string pendingAction: ""
    readonly property var modes: ["plain-text", "json-format", "json-compact", "json-string", "html-text", "html-markdown", "markdown-text", "markdown-html"]

    function request(action) {
        if (clipboardTools.busy)
            return
        if (clipboardTools.source.length > 0 && !clipboardTools.copied) {
            pendingAction = action
            discard.open()
        } else {
            perform(action)
        }
    }

    function perform(action) {
        if (action === "read")
            clipboardTools.readClipboard()
        else if (action === "clear")
            clipboardTools.clear()
        else {
            clipboardTools.clear()
            allowClose = true
            close()
        }
    }

    onClosing: function(event) {
        if (!allowClose && (clipboardTools.busy || (clipboardTools.source.length > 0 && !clipboardTools.copied))) {
            event.accepted = false
            if (clipboardTools.busy)
                clipboardTools.cancel()
            else
                request("close")
        } else {
            clipboardTools.clear()
            allowClose = false
        }
    }

    Shortcut { sequence: "Ctrl+R"; enabled: !clipboardTools.busy && !discard.opened && !help.opened; onActivated: win.request("read") }
    Shortcut { sequence: "Ctrl+Return"; enabled: !clipboardTools.busy && !discard.opened && !help.opened; onActivated: clipboardTools.preview() }
    Shortcut { sequence: "Ctrl+Shift+C"; enabled: clipboardTools.ready && !discard.opened && !help.opened; onActivated: clipboardTools.copyResult() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            WfTopBar {
                iconName: "clipboard"
                title: qsTr("Raccoon")

                WfComboBox {
                    id: conversion
                    objectName: "clipboardMode"
                    Layout.preferredWidth: 210
                    enabled: !clipboardTools.busy
                    model: [
                        qsTr("Plain text"),
                        qsTr("Format JSON"),
                        qsTr("Compact JSON"),
                        qsTr("Text to JSON string"),
                        qsTr("HTML to plain text"),
                        qsTr("HTML to Markdown"),
                        qsTr("Markdown to plain text"),
                        qsTr("Markdown to HTML")
                    ]
                    currentIndex: win.modes.indexOf(clipboardTools.mode)
                    onActivated: clipboardTools.mode = win.modes[currentIndex]
                }

                WfButton {
                    iconName: "clipboard"
                    text: qsTr("Read clipboard")
                    shortcutHint: "Ctrl+R"
                    enabled: !clipboardTools.busy
                    onClicked: win.request("read")
                }

                WfButton {
                    iconName: "play"
                    text: qsTr("Preview")
                    shortcutHint: "Ctrl+Enter"
                    primary: !clipboardTools.ready
                    enabled: !clipboardTools.busy
                    onClicked: clipboardTools.preview()
                }

                WfButton {
                    iconName: "clear"
                    subtle: true
                    danger: true
                    text: qsTr("Clear")
                    enabled: !clipboardTools.busy
                    onClicked: win.request("clear")
                }

                WfButton {
                    visible: clipboardTools.busy
                    iconName: "stop"
                    danger: true
                    text: qsTr("Cancel")
                    onClicked: clipboardTools.cancel()
                }

                Item { Layout.fillWidth: true }

                WfButton {
                    iconName: "help"
                    subtle: true
                    tooltipText: qsTr("Keyboard shortcuts")
                    shortcutHint: "F1"
                    onClicked: help.opened ? help.close() : help.open()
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
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredWidth: 1
                        color: theme.background

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 0

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 34
                                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.03)

                                Label {
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    verticalAlignment: Text.AlignVCenter
                                    text: qsTr("Source")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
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
                                    id: source
                                    objectName: "clipboardSource"
                                    leftPadding: 12
                                    rightPadding: 12
                                    topPadding: 10
                                    bottomPadding: 10
                                    textFormat: TextEdit.PlainText
                                    wrapMode: TextEdit.Wrap
                                    selectByMouse: true
                                    readOnly: clipboardTools.busy
                                    color: theme.foreground
                                    selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                    selectedTextColor: theme.foreground
                                    font.pixelSize: 13
                                    placeholderText: qsTr("Type text or choose Read clipboard…")
                                    placeholderTextColor: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.42)
                                    background: null
                                    onTextChanged: {
                                        if (win.updatingSource)
                                            return
                                        win.updatingSource = true
                                        clipboardTools.editSource(source.textDocument)
                                        win.sourceSnapshot = clipboardTools.source
                                        win.updatingSource = false
                                    }
                                }
                            }
                        }
                    }

                    WfCard {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredWidth: 1
                        color: theme.background
                        accented: clipboardTools.ready

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 0

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 34
                                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.03)

                                Label {
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    verticalAlignment: Text.AlignVCenter
                                    text: qsTr("Result preview")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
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
                                    objectName: "clipboardResult"
                                    leftPadding: 12
                                    rightPadding: 12
                                    topPadding: 10
                                    bottomPadding: 10
                                    text: clipboardTools.result
                                    textFormat: TextEdit.PlainText
                                    wrapMode: TextEdit.Wrap
                                    readOnly: true
                                    selectByMouse: true
                                    color: theme.foreground
                                    selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                    selectedTextColor: theme.foreground
                                    font.pixelSize: 13
                                    placeholderText: qsTr("Your converted text appears here.")
                                    placeholderTextColor: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.42)
                                    background: null
                                }
                            }
                        }
                    }
                }
            }

            WfStatusBar {
                statusText: clipboardTools.busy ? qsTr("Working…") : (clipboardTools.ready ? qsTr("Ready") : qsTr("Idle"))
                statusTone: clipboardTools.ready ? "active" : "idle"
                message: clipboardTools.message.length > 0
                    ? clipboardTools.message
                    : (clipboardTools.mode.indexOf("html-") === 0
                        ? qsTr("Reads HTML from the clipboard, or accepts pasted HTML source.")
                        : qsTr("Reads plain text from the clipboard, or accepts typed text."))

                WfButton {
                    objectName: "clipboardCopy"
                    iconName: "copy"
                    compact: true
                    primary: true
                    text: qsTr("Copy result")
                    shortcutHint: "Ctrl+Shift+C"
                    enabled: clipboardTools.ready
                    onClicked: clipboardTools.copyResult()
                }
            }
        }
    }

    WfDialog {
        id: discard
        objectName: "clipboardDiscard"
        title: qsTr("Discard this draft?")
        standardButtons: Dialog.Discard | Dialog.Cancel
        contentItem: Label {
            text: qsTr("This text has not been copied. Discard it and continue?")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rightToLeft
        }
        onDiscarded: win.perform(win.pendingAction)
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rightToLeft
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    WfHelpOverlay {
        id: help
        objectName: "clipboardHelp"
        rtl: win.rightToLeft
        heading: qsTr("Raccoon shortcuts")
        summary: qsTr("Convert clipboard or typed text locally (up to 256 KiB input / 1 MiB output) across plain text, JSON, HTML, and Markdown. Drafts stay in memory and clear on close.")
        shortcuts: [
            { keys: "Ctrl+R", action: qsTr("Read clipboard") },
            { keys: "Ctrl+Enter", action: qsTr("Preview") },
            { keys: "Ctrl+Shift+C", action: qsTr("Copy result") },
            { keys: "F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Ctrl+W / Ctrl+Q", action: qsTr("Close") }
        ]
    }
}
