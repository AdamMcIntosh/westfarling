import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1020
    height: 740
    minimumWidth: 780
    minimumHeight: 580
    visible: true
    title: qsTr("Badger — Hosts Editor")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property bool loading: true
    property bool allowClose: false
    property string pending: ""

    function request(action) {
        if (hostsEditor.dirty) {
            pending = action
            discard.open()
        } else {
            proceed(action)
        }
    }
    function proceed(action) {
        if (action === "close") {
            allowClose = true
            win.close()
        } else if (action === "reload") {
            hostsEditor.reload()
        } else if (action === "restore") {
            if (hostsEditor.preview(true))
                confirmation.open()
        }
    }
    function review() {
        if (hostsEditor.preview(false))
            confirmation.open()
    }

    Component.onCompleted: {
        hostsEditor.reload()
        editor.text = hostsEditor.text
        loading = false
    }
    Connections {
        target: hostsEditor
        function onTextChanged() {
            win.loading = true
            editor.text = hostsEditor.text
            win.loading = false
        }
    }
    onClosing: function(event) {
        if (hostsEditor.busy)
            event.accepted = false
        else if (hostsEditor.dirty && !allowClose) {
            event.accepted = false
            win.request("close")
        }
    }

    Shortcut { sequence: "Ctrl+S"; enabled: !hostsEditor.busy; onActivated: win.review() }
    Shortcut { sequence: "Ctrl+R"; enabled: !hostsEditor.busy; onActivated: win.request("reload") }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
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
                iconName: "shield"
                title: qsTr("Badger")
                subtitle: "/etc/hosts"

                Item { Layout.fillWidth: true }

                WfButton {
                    iconName: "refresh"
                    compact: true
                    text: qsTr("Reload")
                    shortcutHint: "Ctrl+R"
                    enabled: !hostsEditor.busy
                    onClicked: win.request("reload")
                }

                WfButton {
                    iconName: "undo"
                    compact: true
                    text: qsTr("Restore previous")
                    enabled: !hostsEditor.busy && hostsEditor.canRestore
                    onClicked: win.request("restore")
                }

                WfButton {
                    iconName: "save"
                    compact: true
                    primary: hostsEditor.dirty
                    text: qsTr("Review save")
                    shortcutHint: "Ctrl+S"
                    enabled: !hostsEditor.busy && hostsEditor.dirty
                    onClicked: win.review()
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

                            Label {
                                anchors.fill: parent
                                anchors.leftMargin: 14
                                anchors.rightMargin: 14
                                verticalAlignment: Text.AlignVCenter
                                text: qsTr("Edit /etc/hosts. Review changes before an authenticated save. Comments and aliases are preserved.")
                                textFormat: Text.PlainText
                                font.pixelSize: 12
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
                            clip: true

                            TextArea {
                                id: editor
                                objectName: "hostsText"
                                leftPadding: 14
                                rightPadding: 14
                                topPadding: 12
                                bottomPadding: 12
                                textFormat: TextEdit.PlainText
                                wrapMode: TextEdit.NoWrap
                                selectByMouse: true
                                readOnly: hostsEditor.busy
                                color: theme.foreground
                                selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                selectedTextColor: theme.foreground
                                font.family: "monospace"
                                font.pixelSize: 13
                                background: null
                                onTextChanged: {
                                    if (!win.loading)
                                        hostsEditor.updateDocument(textDocument)
                                }
                            }
                        }
                    }
                }
            }

            WfStatusBar {
                statusText: hostsEditor.busy
                    ? qsTr("Waiting for authentication or save…")
                    : (hostsEditor.dirty ? qsTr("Unsaved changes") : qsTr("No unsaved changes"))
                statusTone: hostsEditor.dirty ? "warning" : "active"
                message: hostsEditor.message

                WfButton {
                    visible: hostsEditor.busy
                    iconName: "stop"
                    compact: true
                    danger: true
                    text: qsTr("Cancel save")
                    onClicked: hostsEditor.cancel()
                }
            }
        }
    }

    WfDialog {
        id: confirmation
        objectName: "hostsConfirmation"
        title: qsTr("Review hosts changes")
        standardButtons: Dialog.Save | Dialog.Cancel
        onAccepted: hostsEditor.apply()
        contentItem: ColumnLayout {
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true
            spacing: 10

            WfCard {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(340, win.height - 300)
                recessed: true

                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 8
                    contentWidth: availableWidth
                    clip: true

                    TextArea {
                        text: hostsEditor.review
                        textFormat: TextEdit.PlainText
                        readOnly: true
                        selectByMouse: true
                        wrapMode: TextEdit.Wrap
                        color: theme.foreground
                        font.family: "monospace"
                        font.pixelSize: 12
                        background: null
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Save requests administrator authentication. A backup is created before replacement. Applications may cache host mappings.")
                textFormat: Text.PlainText
                font.pixelSize: 12
                color: theme.foreground
                opacity: 0.68
                wrapMode: Text.Wrap
            }
        }
    }

    WfDialog {
        id: discard
        objectName: "hostsDiscard"
        title: qsTr("Discard unsaved changes?")
        standardButtons: Dialog.Discard | Dialog.Cancel
        onDiscarded: win.proceed(win.pending)
        contentItem: Label {
            text: qsTr("Your draft has not been saved.")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rightToLeft
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rightToLeft
        heading: qsTr("Badger shortcuts")
        summary: qsTr("Validate IPv4/IPv6 host mappings, review a diff before authenticated replacement via westfarthing-hosts-save, and keep automatic backups for guarded restore.")
        shortcuts: [
            { keys: "Ctrl+S", action: qsTr("Review save") },
            { keys: "Ctrl+R", action: qsTr("Reload") },
            { keys: "Ctrl+Z / Ctrl+Shift+Z", action: qsTr("Undo or redo typing") },
            { keys: "F1 / Ctrl+?", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Ctrl+W / Ctrl+Q", action: qsTr("Close") }
        ]
    }
}
