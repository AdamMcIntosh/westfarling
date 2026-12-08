import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 860
    height: 620
    minimumWidth: 680
    minimumHeight: 500
    visible: true
    title: qsTr("Lynx — Quick Preview")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property bool hiddenForPreview: false

    Component.onCompleted: {
        if (initialPreviewFiles.length)
            quickPreview.setFiles(initialPreviewFiles)
    }
    onClosing: {
        hiddenForPreview = false
        quickPreview.release()
    }

    Connections {
        target: quickPreview
        function onPreviewRequested() {
            win.hiddenForPreview = true
            win.hide()
        }
        function onChanged() {
            if (win.hiddenForPreview && !quickPreview.active && !quickPreview.busy) {
                win.hiddenForPreview = false
                win.show()
                win.raise()
                win.requestActivate()
            }
        }
    }

    Shortcut { sequence: "Escape"; enabled: !help.opened; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+B"; enabled: !quickPreview.busy && !help.opened; onActivated: quickPreview.browse() }
    Shortcut { sequence: "?"; enabled: !path.activeFocus; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        DropArea {
            anchors.fill: parent
            enabled: !quickPreview.busy
            onDropped: function(drop) {
                if (drop.hasUrls) {
                    quickPreview.setFiles(drop.urls)
                    drop.acceptProposedAction()
                }
            }
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            WfTopBar {
                iconName: "eye"
                title: qsTr("Lynx")

                WfTextField {
                    id: path
                    objectName: "previewPath"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 220
                    implicitHeight: 32
                    placeholderText: qsTr("Local file path")
                    enabled: !quickPreview.busy
                    onAccepted: quickPreview.setPath(text)
                }

                WfButton {
                    iconName: "eye"
                    text: qsTr("Preview")
                    primary: true
                    enabled: !quickPreview.busy && path.text.length > 0
                    onClicked: quickPreview.setPath(path.text)
                }

                WfButton {
                    iconName: "folder"
                    text: quickPreview.usingFolio ? qsTr("Browse in Folio") : qsTr("Browse in Strata")
                    shortcutHint: "Ctrl+B"
                    enabled: !quickPreview.busy
                    onClicked: quickPreview.browse()
                }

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

                ListView {
                    id: filesList
                    objectName: "previewFiles"
                    anchors.fill: parent
                    anchors.margins: 16
                    clip: true
                    visible: filesList.count > 0
                    model: quickPreview.files
                    spacing: 6
                    ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                    delegate: WfCard {
                        id: fileRow
                        required property var modelData
                        required property int index
                        readonly property bool selected: fileRow.index === quickPreview.index
                        width: ListView.view.width
                        height: 52
                        accented: fileRow.selected

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 14
                            anchors.rightMargin: 14
                            spacing: 12

                            WfIcon {
                                name: "file"
                                size: 16
                                color: fileRow.selected ? theme.accent : theme.foreground
                                opacity: fileRow.selected ? 1.0 : 0.7
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 1

                                Label {
                                    Layout.fillWidth: true
                                    text: fileRow.modelData.name
                                    textFormat: Text.PlainText
                                    font.pixelSize: 13
                                    font.weight: fileRow.selected ? Font.DemiBold : Font.Medium
                                    color: theme.foreground
                                    elide: Text.ElideRight
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: fileRow.modelData.path
                                    textFormat: Text.PlainText
                                    font.pixelSize: 11
                                    color: theme.foreground
                                    opacity: 0.55
                                    elide: Text.ElideMiddle
                                }
                            }

                            WfIcon {
                                name: "eye"
                                size: 14
                                color: theme.foreground
                                opacity: fileMouse.containsMouse || fileRow.selected ? 0.85 : 0.35
                            }
                        }

                        MouseArea {
                            id: fileMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            enabled: !quickPreview.busy
                            cursorShape: Qt.PointingHandCursor
                            onClicked: quickPreview.show(fileRow.index)
                        }
                    }
                }

                Item {
                    anchors.fill: parent
                    visible: filesList.count === 0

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
                                name: "eye"
                                size: 22
                                color: theme.accent
                            }
                        }

                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: qsTr("Drop files to preview")
                            textFormat: Text.PlainText
                            font.pixelSize: 20
                            font.weight: Font.DemiBold
                            color: theme.foreground
                            wrapMode: Text.Wrap
                        }

                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: qsTr("Drop up to 200 local files here, paste a path above, or browse in Strata to inspect files non-destructively with Sushi.")
                            textFormat: Text.PlainText
                            font.pixelSize: 13
                            lineHeight: 1.25
                            color: theme.foreground
                            opacity: 0.66
                            wrapMode: Text.Wrap
                        }

                        WfButton {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.topMargin: 4
                            iconName: "folder"
                            text: quickPreview.usingFolio ? qsTr("Browse in Folio") : qsTr("Browse in Strata")
                            enabled: !quickPreview.busy
                            onClicked: quickPreview.browse()
                        }
                    }
                }
            }

            WfStatusBar {
                statusText: quickPreview.busy ? qsTr("Working…") : (filesList.count > 0 ? qsTr("Ready") : qsTr("Idle"))
                statusTone: filesList.count > 0 ? "active" : "idle"
                message: quickPreview.message
            }
        }
    }

    WfHelpOverlay {
        id: help
        objectName: "previewHelp"
        rtl: win.rightToLeft
        heading: qsTr("Lynx shortcuts")
        summary: qsTr("Preview up to 200 local files through Sushi without modifying them. Inside Sushi, arrow keys navigate between files and Escape returns to Lynx.")
        shortcuts: [
            { keys: "Ctrl+B", action: quickPreview.usingFolio ? qsTr("Browse in Folio") : qsTr("Browse in Strata") },
            { keys: "? / F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Escape / Ctrl+W", action: qsTr("Close") }
        ]
    }
}
