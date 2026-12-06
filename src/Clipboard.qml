import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1040; height: 760
    minimumWidth: 760; minimumHeight: 640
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
        if (updatingSource || sourceSnapshot === clipboardTools.source) return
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
        if (clipboardTools.busy) return
        if (clipboardTools.source.length > 0 && !clipboardTools.copied) { pendingAction = action; discard.open() }
        else perform(action)
    }
    function perform(action) {
        if (action === "read") clipboardTools.readClipboard()
        else if (action === "clear") clipboardTools.clear()
        else { clipboardTools.clear(); allowClose = true; close() }
    }
    onClosing: function(event) {
        if (!allowClose && (clipboardTools.busy || (clipboardTools.source.length > 0 && !clipboardTools.copied))) {
            event.accepted = false
            if (clipboardTools.busy) clipboardTools.cancel()
            else request("close")
        } else { clipboardTools.clear(); allowClose = false }
    }
    Shortcut { sequence: "Ctrl+R"; enabled: !clipboardTools.busy; onActivated: win.request("read") }
    Shortcut { sequence: "Ctrl+Return"; enabled: !clipboardTools.busy; onActivated: clipboardTools.preview() }
    Shortcut { sequence: "Ctrl+Shift+C"; enabled: clipboardTools.ready; onActivated: clipboardTools.copyResult() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 24; spacing: 12
            Label { text: qsTr("Raccoon — Clipboard Tools"); font.pixelSize: 24; font.bold: true; Layout.fillWidth: true; wrapMode: Text.Wrap }
            Label { text: qsTr("Convert text locally. Preview first, then copy the result."); Layout.fillWidth: true; wrapMode: Text.Wrap }
            ComboBox {
                id: conversion; objectName: "clipboardMode"
                Layout.fillWidth: true
                Material.roundedScale: theme.radius
                enabled: !clipboardTools.busy
                model: [qsTr("Plain text"), qsTr("Format JSON"), qsTr("Compact JSON"), qsTr("Text to JSON string"), qsTr("HTML to plain text"), qsTr("HTML to Markdown"), qsTr("Markdown to plain text"), qsTr("Markdown to HTML")]
                currentIndex: win.modes.indexOf(clipboardTools.mode)
                onActivated: clipboardTools.mode = win.modes[currentIndex]
            }
            RowLayout {
                spacing: 12
                Button { text: qsTr("Read clipboard"); enabled: !clipboardTools.busy; onClicked: win.request("read"); Material.roundedScale: theme.radius }
                Button { text: qsTr("Preview"); enabled: !clipboardTools.busy; onClicked: clipboardTools.preview(); Material.roundedScale: theme.radius }
                Button { text: qsTr("Clear"); enabled: !clipboardTools.busy; onClicked: win.request("clear"); Material.roundedScale: theme.radius }
                Button { text: qsTr("Cancel"); visible: clipboardTools.busy; onClicked: clipboardTools.cancel(); Material.roundedScale: theme.radius }
                Item { Layout.fillWidth: true }
                Button { text: qsTr("Help"); onClicked: help.open(); Material.roundedScale: theme.radius }
            }
            Label {
                text: clipboardTools.mode.indexOf("html-") === 0 ? qsTr("Reads HTML from the clipboard, or accepts pasted HTML source below.") : qsTr("Reads plain text from the clipboard, or accepts typed text below.")
                Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.8
            }
            RowLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; spacing: 16
                ColumnLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                    Label { text: qsTr("Source"); font.bold: true }
                    ScrollView {
                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                        TextArea {
                            id: source; objectName: "clipboardSource"
                            textFormat: TextEdit.PlainText
                            wrapMode: TextEdit.Wrap
                            selectByMouse: true; readOnly: clipboardTools.busy
                            placeholderText: qsTr("Type text or choose Read clipboard…")
                            onTextChanged: {
                                if (win.updatingSource) return
                                win.updatingSource = true
                                clipboardTools.editSource(source.textDocument)
                                win.sourceSnapshot = clipboardTools.source
                                win.updatingSource = false
                            }
                            Material.roundedScale: theme.radius
                        }
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                    Label { text: qsTr("Result preview"); font.bold: true }
                    ScrollView {
                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                        TextArea {
                            objectName: "clipboardResult"
                            text: clipboardTools.result
                            textFormat: TextEdit.PlainText
                            wrapMode: TextEdit.Wrap
                            readOnly: true; selectByMouse: true
                            placeholderText: qsTr("Your converted text appears here.")
                            Material.roundedScale: theme.radius
                        }
                    }
                }
            }
            Label { text: clipboardTools.message; textFormat: Text.PlainText; visible: text.length > 0; Layout.fillWidth: true; wrapMode: Text.Wrap }
            RowLayout {
                Label { text: qsTr("Copy result replaces the clipboard with plain text. Paste into your app yourself."); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.8 }
                Button {
                    objectName: "clipboardCopy"; text: qsTr("Copy result")
                    enabled: clipboardTools.ready
                    onClicked: clipboardTools.copyResult()
                    Material.roundedScale: theme.radius
                }
            }
        }
    }
    Dialog {
        id: discard; objectName: "clipboardDiscard"
        width: Math.min(520, win.width - 48)
        anchors.centerIn: Overlay.overlay; modal: true; focus: true
        title: qsTr("Discard this draft?")
        standardButtons: Dialog.Discard | Dialog.Cancel
        Material.roundedScale: theme.radius
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.radius }
        contentItem: Label {
            text: qsTr("This text has not been copied. Discard it and continue?")
            wrapMode: Text.Wrap
            LayoutMirroring.enabled: win.rightToLeft
        }
        onDiscarded: win.perform(win.pendingAction)
        Component.onCompleted: { footer.LayoutMirroring.enabled = win.rightToLeft; footer.LayoutMirroring.childrenInherit = true }
    }
    Dialog {
        id: help; objectName: "clipboardHelp"
        width: Math.min(580, win.width - 48)
        anchors.centerIn: Overlay.overlay; modal: true; focus: true
        title: qsTr("Clipboard tools help")
        standardButtons: Dialog.Close
        Material.roundedScale: theme.radius
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.radius }
        contentItem: Label {
            text: qsTr("Ctrl+R: read clipboard\nCtrl+Enter: preview\nCtrl+Shift+C: copy result\nCtrl+W / Ctrl+Q: close tool\nF1: help\n\nInput: up to 256 KiB; result: up to 1 MiB. JSON formatting requires valid JSON. HTML and Markdown use Qt's supported subset and may lose formatting. Results are shown as source text; no scripts or remote resources run. Drafts are held in memory and cleared when the window closes. No clipboard history or automatic paste.")
            wrapMode: Text.Wrap
            LayoutMirroring.enabled: win.rightToLeft
        }
        Component.onCompleted: { footer.LayoutMirroring.enabled = win.rightToLeft; footer.LayoutMirroring.childrenInherit = true }
    }
}
