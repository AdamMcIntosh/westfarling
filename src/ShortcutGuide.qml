import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1020
    height: 740
    minimumWidth: 740
    minimumHeight: 540
    visible: true
    title: qsTr("Meerkat — Shortcut Guide")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    Component.onCompleted: {
        shortcutGuide.refresh()
        searchField.forceActiveFocus()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        WfTopBar {
            iconName: "keyboard"
            title: qsTr("Meerkat")

            WfTextField {
                id: searchField
                objectName: "shortcutSearchField"
                Layout.fillWidth: true
                Layout.minimumWidth: 180
                implicitHeight: 32
                placeholderText: qsTr("Search keys, actions, or application names")
                text: shortcutGuide.query
                onTextEdited: shortcutGuide.query = text
            }

            WfToolGroup {
                WfButton { objectName: "filter_all"; compact: true; subtle: true; text: qsTr("All"); selected: shortcutGuide.sourceFilter === "all"; onClicked: shortcutGuide.sourceFilter = "all" }
                WfButton { objectName: "filter_desktop"; compact: true; subtle: true; text: qsTr("Desktop"); selected: shortcutGuide.sourceFilter === "desktop"; onClicked: shortcutGuide.sourceFilter = "desktop" }
                WfButton { objectName: "filter_westfarthing"; compact: true; subtle: true; text: qsTr("Westfarthing"); selected: shortcutGuide.sourceFilter === "westfarthing"; onClicked: shortcutGuide.sourceFilter = "westfarthing" }
                WfButton { objectName: "filter_manifests"; compact: true; subtle: true; text: qsTr("App manifests"); selected: shortcutGuide.sourceFilter === "manifests"; onClicked: shortcutGuide.sourceFilter = "manifests" }
            }

            WfButton {
                objectName: "openOmarchyBindingsButton"
                iconName: "window"
                compact: true
                primary: true
                text: qsTr("Open Omarchy bindings menu")
                enabled: shortcutGuide.canLaunchMenu
                onClicked: shortcutGuide.openOmarchyMenu()
            }

            WfButton {
                objectName: "refreshShortcutsButton"
                iconName: "refresh"
                subtle: true
                compact: true
                tooltipText: qsTr("Refresh")
                shortcutHint: "Ctrl+R"
                enabled: !shortcutGuide.busy
                onClicked: shortcutGuide.refresh()
            }

            WfButton {
                objectName: "shortcutsHelpButton"
                iconName: "help"
                subtle: true
                compact: true
                tooltipText: qsTr("Keyboard shortcuts")
                shortcutHint: "F1"
                onClicked: help.opened ? help.close() : help.open()
            }
        }

        // Compact compositor drag & zoom summary bar.
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: summaryFlow.implicitHeight + 16
            color: theme.background

            Flow {
                id: summaryFlow
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 8

                WfCard {
                    implicitWidth: moveLbl.implicitWidth + 20
                    implicitHeight: 26

                    Label {
                        id: moveLbl
                        objectName: "moveDragLabel"
                        anchors.centerIn: parent
                        text: qsTr("Move window drag: %1").arg(shortcutGuide.moveSummary)
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        color: theme.foreground
                    }
                }

                WfCard {
                    implicitWidth: resizeLbl.implicitWidth + 20
                    implicitHeight: 26

                    Label {
                        id: resizeLbl
                        objectName: "resizeDragLabel"
                        anchors.centerIn: parent
                        text: qsTr("Resize window drag: %1").arg(shortcutGuide.resizeSummary)
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        color: theme.foreground
                    }
                }

                WfCard {
                    implicitWidth: zoomLbl.implicitWidth + 20
                    implicitHeight: 26

                    Label {
                        id: zoomLbl
                        objectName: "zoomSummaryLabel"
                        anchors.centerIn: parent
                        text: qsTr("Compositor zoom: %1").arg(shortcutGuide.zoomSummary)
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        color: theme.foreground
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
                id: list
                objectName: "shortcutList"
                anchors.fill: parent
                anchors.margins: 14
                clip: true
                spacing: 5
                model: shortcutGuide.entries
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                delegate: WfCard {
                    id: entryCard
                    required property var modelData
                    width: list.width
                    height: Math.max(44, rowLayout.implicitHeight + 14)

                    RowLayout {
                        id: rowLayout
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 14

                        Rectangle {
                            Layout.preferredWidth: Math.min(220, Math.max(110, keyBadgeText.implicitWidth + 20))
                            implicitHeight: Math.max(24, keyBadgeText.implicitHeight + 8)
                            radius: Math.min(4, theme.radius)
                            color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, theme.light ? 0.06 : 0.065)
                            border.width: 1
                            border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.12)

                            Label {
                                id: keyBadgeText
                                anchors.fill: parent
                                anchors.leftMargin: 8
                                anchors.rightMargin: 8
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                text: entryCard.modelData.keys || ""
                                textFormat: Text.PlainText
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                color: theme.accent
                                elide: Text.ElideRight
                            }
                        }

                        Label {
                            Layout.fillWidth: true
                            text: entryCard.modelData.action || ""
                            textFormat: Text.PlainText
                            font.pixelSize: 13
                            color: theme.foreground
                            wrapMode: Text.Wrap
                        }

                        Rectangle {
                            visible: (entryCard.modelData.group || "").length > 0
                            implicitWidth: grpLbl.implicitWidth + 14
                            implicitHeight: 22
                            radius: Math.min(4, theme.radius)
                            color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.055)

                            Label {
                                id: grpLbl
                                anchors.centerIn: parent
                                text: entryCard.modelData.group || ""
                                textFormat: Text.PlainText
                                font.pixelSize: 11
                                color: theme.foreground
                                opacity: 0.68
                            }
                        }
                    }
                }
            }

            Label {
                anchors.centerIn: parent
                width: parent.width - 48
                horizontalAlignment: Text.AlignHCenter
                textFormat: Text.PlainText
                font.pixelSize: 13
                color: theme.foreground
                opacity: 0.58
                wrapMode: Text.Wrap
                visible: shortcutGuide.entries.length === 0 && !shortcutGuide.busy
                text: qsTr("No shortcuts matched the current search and filter.")
            }
        }

        WfStatusBar {
            statusText: shortcutGuide.busy ? qsTr("Working…") : qsTr("Entries: %1").arg(shortcutGuide.entries.length)
            statusTone: shortcutGuide.entries.length > 0 ? "active" : "idle"
            message: shortcutGuide.message
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rtl
        heading: qsTr("Meerkat shortcuts")
        summary: qsTr("Meerkat inspects live Hyprland bindings (including mouse drag move/resize and compositor zoom), lists Westfarthing commands, and loads optional JSON shortcut manifests from ~/.config/westfarthing/shortcuts/*.json.")
        shortcuts: [
            { keys: "Ctrl+F", action: qsTr("Focus search") },
            { keys: "Ctrl+R", action: qsTr("Refresh") },
            { keys: "F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Escape / Ctrl+W", action: qsTr("Close") }
        ]
    }

    Shortcut { sequence: "Ctrl+F"; enabled: !help.opened; onActivated: searchField.forceActiveFocus() }
    Shortcut { sequence: "Ctrl+R"; enabled: !shortcutGuide.busy && !help.opened; onActivated: shortcutGuide.refresh() }
    Shortcut { sequence: "Ctrl+W"; enabled: !help.opened; onActivated: win.close() }
    Shortcut { sequence: "Escape"; enabled: !help.opened; onActivated: { if (searchField.activeFocus && searchField.text.length > 0) { searchField.text = ""; shortcutGuide.query = "" } else win.close() } }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
}
