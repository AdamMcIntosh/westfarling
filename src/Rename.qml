import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1060
    height: 760
    minimumWidth: 800
    minimumHeight: 620
    visible: true
    title: qsTr("Otter — Bulk Rename")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    property var files: initialRenameFiles
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft

    function preview() {
        renamer.preview(files, find.text, replacement.text, regex.checked, matchCase.checked, extension.checked)
    }
    function selectFiles(urls) {
        files = urls
        renamer.invalidate()
    }

    onClosing: function(close) {
        if (renamer.busy) {
            close.accepted = false
            renamer.cancel()
        }
    }

    Connections { target: filePicker; function onSelected(urls) { win.selectFiles(urls) } }

    Shortcut { sequence: "Ctrl+O"; enabled: !renamer.busy && !applyDialog.opened && !recoverDialog.opened && !forgetDialog.opened && !help.opened; onActivated: filePicker.openFiles() }
    Shortcut { sequence: "Ctrl+Return"; enabled: !renamer.busy && !applyDialog.opened && !recoverDialog.opened && !forgetDialog.opened && !help.opened; onActivated: win.preview() }
    Shortcut { sequence: "Ctrl+Z"; enabled: !renamer.busy && renamer.hasJournal && !applyDialog.opened && !recoverDialog.opened && !forgetDialog.opened && !help.opened; onActivated: recoverDialog.open() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.opened ? help.close() : help.open() }

    DropArea {
        anchors.fill: parent
        enabled: !renamer.busy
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
                iconName: "pen"
                title: qsTr("Otter")

                WfButton {
                    iconName: "folder"
                    text: qsTr("Select files…")
                    shortcutHint: "Ctrl+O"
                    primary: win.files.length === 0
                    enabled: !renamer.busy
                    onClicked: filePicker.openFiles()
                }

                Item { Layout.fillWidth: true }

                WfButton {
                    visible: renamer.hasJournal
                    iconName: "undo"
                    text: qsTr("Undo / Recover…")
                    shortcutHint: "Ctrl+Z"
                    enabled: !renamer.busy
                    onClicked: recoverDialog.open()
                }

                WfButton {
                    visible: renamer.hasJournal
                    iconName: "clear"
                    subtle: true
                    danger: true
                    text: qsTr("Forget undo…")
                    enabled: !renamer.busy && renamer.completed
                    onClicked: forgetDialog.open()
                }

                WfButton {
                    objectName: "renamePreview"
                    iconName: "eye"
                    text: qsTr("Preview")
                    shortcutHint: "Ctrl+Enter"
                    primary: win.files.length > 0 && !renamer.canApply
                    enabled: !renamer.busy
                    onClicked: win.preview()
                }

                WfButton {
                    objectName: "renameApply"
                    iconName: "check"
                    text: qsTr("Apply rename…")
                    primary: renamer.canApply
                    enabled: renamer.canApply
                    onClicked: applyDialog.open()
                }

                WfButton {
                    visible: renamer.busy
                    iconName: "stop"
                    danger: true
                    text: qsTr("Cancel")
                    onClicked: renamer.cancel()
                }

                WfButton {
                    iconName: "help"
                    subtle: true
                    tooltipText: qsTr("Keyboard shortcuts")
                    shortcutHint: "F1"
                    onClicked: help.opened ? help.close() : help.open()
                }
            }

            // Rule editor bar.
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: ruleCol.implicitHeight + 24
                color: theme.background

                ColumnLayout {
                    id: ruleCol
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 8
                    enabled: !renamer.busy

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        WfTextField {
                            id: find
                            objectName: "renameFind"
                            Layout.fillWidth: true
                            placeholderText: qsTr("Find")
                            onTextChanged: renamer.invalidate()
                        }

                        WfIcon {
                            name: "arrow"
                            size: 14
                            color: theme.foreground
                            opacity: 0.45
                        }

                        WfTextField {
                            id: replacement
                            objectName: "renameReplacement"
                            Layout.fillWidth: true
                            placeholderText: qsTr("Replace with")
                            onTextChanged: renamer.invalidate()
                        }

                        WfToolGroup {
                            WfButton {
                                id: regex
                                checkable: true
                                compact: true
                                subtle: true
                                text: qsTr("Regular expression")
                                selected: checked
                                onToggled: renamer.invalidate()
                            }
                            WfButton {
                                id: matchCase
                                checkable: true
                                checked: true
                                compact: true
                                subtle: true
                                text: qsTr("Match case")
                                selected: checked
                                onToggled: renamer.invalidate()
                            }
                            WfButton {
                                id: extension
                                checkable: true
                                compact: true
                                subtle: true
                                text: qsTr("Include extension")
                                selected: checked
                                onToggled: renamer.invalidate()
                            }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        visible: regex.checked || renamer.hasJournal

                        Label {
                            visible: regex.checked
                            Layout.fillWidth: true
                            text: qsTr("Use \\1, \\2, … for captured groups in the replacement.")
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            color: theme.foreground
                            opacity: 0.62
                            wrapMode: Text.Wrap
                        }

                        Label {
                            visible: renamer.hasJournal
                            Layout.fillWidth: true
                            text: renamer.completed
                                ? qsTr("A saved batch can be undone. Forget it only when you no longer need undo.")
                                : qsTr("An unfinished batch needs recovery. Keep its record until the original names are restored.")
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            color: theme.accent
                            wrapMode: Text.Wrap
                        }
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

                ListView {
                    id: previewList
                    objectName: "renameList"
                    anchors.fill: parent
                    anchors.margins: 16
                    clip: true
                    spacing: 8
                    visible: previewList.count > 0
                    model: renamer.rows
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: WfCard {
                        id: rCard
                        required property var modelData
                        width: ListView.view.width
                        implicitHeight: rCol.implicitHeight + 22

                        ColumnLayout {
                            id: rCol
                            anchors.fill: parent
                            anchors.margins: 11
                            spacing: 4

                            Label {
                                text: qsTr("Before: %1").arg(rCard.modelData.from)
                                Layout.fillWidth: true
                                wrapMode: Text.WrapAnywhere
                                textFormat: Text.PlainText
                                font.pixelSize: 12
                                color: theme.foreground
                                opacity: 0.62
                            }

                            Label {
                                text: qsTr("After: %1").arg(rCard.modelData.to)
                                Layout.fillWidth: true
                                wrapMode: Text.WrapAnywhere
                                textFormat: Text.PlainText
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                color: rCard.modelData.issue ? (theme.colors.red || "#ef4444") : theme.foreground
                            }

                            Label {
                                visible: text.length > 0
                                text: rCard.modelData.issue
                                color: theme.colors.red || "#ef4444"
                                textFormat: Text.PlainText
                                font.pixelSize: 12
                                Layout.fillWidth: true
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }

                Item {
                    anchors.fill: parent
                    visible: previewList.count === 0

                    ColumnLayout {
                        anchors.centerIn: parent
                        width: Math.min(460, parent.width - 48)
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
                                name: "pen"
                                size: 22
                                color: theme.accent
                            }
                        }

                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: qsTr("%1 files selected — or drop files here").arg(win.files.length)
                            textFormat: Text.PlainText
                            font.pixelSize: 18
                            font.weight: Font.DemiBold
                            color: theme.foreground
                            wrapMode: Text.Wrap
                        }

                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: qsTr("Select files, enter a rename rule, then preview the changes.")
                            textFormat: Text.PlainText
                            font.pixelSize: 13
                            color: theme.foreground
                            opacity: 0.66
                            wrapMode: Text.Wrap
                        }
                    }
                }
            }

            WfStatusBar {
                statusText: renamer.busy ? qsTr("Working…") : (renamer.canApply ? qsTr("Ready") : qsTr("Idle"))
                statusTone: renamer.canApply ? "active" : "idle"
                metaText: win.files.length > 0 ? qsTr("%1 files selected — or drop files here").arg(win.files.length) : ""
                messageObjectName: "renameMessage"
                message: renamer.message
            }
        }
    }

    component ConfirmDialog: WfDialog {
        id: confirmation
        standardButtons: Dialog.Ok | Dialog.Cancel
        property string explanation
        contentItem: Label {
            text: confirmation.explanation
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rightToLeft
        }
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rightToLeft
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    ConfirmDialog {
        id: applyDialog
        objectName: "renameConfirm"
        title: qsTr("Apply these names?")
        explanation: qsTr("Only the previewed files will be renamed. Existing files are never overwritten. An undo record will be saved.")
        onAccepted: renamer.apply()
    }

    ConfirmDialog {
        id: recoverDialog
        title: qsTr("Restore original names?")
        explanation: qsTr("Restore the saved batch. If files were changed, moved, or replaced, recovery stops and keeps the record.")
        onAccepted: renamer.recover()
    }

    ConfirmDialog {
        id: forgetDialog
        title: qsTr("Remove the undo record?")
        explanation: qsTr("The renamed files stay as they are. You will no longer be able to undo this batch.")
        onAccepted: {
            renamer.forget()
            win.files = []
        }
    }

    WfHelpOverlay {
        id: help
        objectName: "renameHelp"
        rtl: win.rightToLeft
        heading: qsTr("Otter shortcuts")
        summary: qsTr("Rename regular files in place with live collision checks and a persistent undo/recovery journal. Folders, symlinks, and hard-linked files are excluded.")
        shortcuts: [
            { keys: "Ctrl+O", action: qsTr("Select files…") },
            { keys: "Ctrl+Enter", action: qsTr("Preview") },
            { keys: "Ctrl+Z", action: qsTr("Undo / Recover…") },
            { keys: "F1 / Ctrl+?", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Ctrl+W", action: qsTr("Close") }
        ]
    }
}
