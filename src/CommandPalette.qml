import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 940
    height: 660
    minimumWidth: 680
    minimumHeight: 480
    visible: true
    title: qsTr("Magpie — Command Palette")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    Component.onCompleted: {
        commandPalette.refresh()
        searchInput.forceActiveFocus()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // Spotlight-style search bar header.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 58
            color: theme.background

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 12

                WfIcon {
                    name: "search"
                    size: 18
                    color: searchInput.activeFocus ? theme.accent : theme.foreground
                    opacity: searchInput.activeFocus ? 1.0 : 0.6
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    Label {
                        anchors.fill: parent
                        verticalAlignment: Text.AlignVCenter
                        maximumLineCount: 1
                        elide: Text.ElideRight
                        textFormat: Text.PlainText
                        font.pixelSize: 15
                        color: theme.foreground
                        opacity: 0.45
                        visible: searchInput.text.length === 0
                        text: qsTr("Search Westfarthing tools, actions, = math (e.g. = 1920*1080), or #HEX colors")
                    }

                    TextInput {
                        id: searchInput
                        objectName: "paletteSearchField"
                        anchors.fill: parent
                        verticalAlignment: TextInput.AlignVCenter
                        clip: true
                        selectByMouse: true
                        color: theme.foreground
                        selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                        selectedTextColor: theme.foreground
                        font.pixelSize: 15
                        text: commandPalette.query
                        onTextEdited: commandPalette.query = text
                        Keys.onDownPressed: function(event) {
                            commandPalette.moveSelection(1)
                            list.positionViewAtIndex(commandPalette.selectedIndex, ListView.Contain)
                            event.accepted = true
                        }
                        Keys.onUpPressed: function(event) {
                            commandPalette.moveSelection(-1)
                            list.positionViewAtIndex(commandPalette.selectedIndex, ListView.Contain)
                            event.accepted = true
                        }
                        Keys.onReturnPressed: function(event) {
                            commandPalette.activateSelected()
                            event.accepted = true
                        }
                        Keys.onEnterPressed: function(event) {
                            commandPalette.activateSelected()
                            event.accepted = true
                        }
                    }
                }

                WfButton {
                    visible: searchInput.text.length > 0
                    iconName: "close"
                    subtle: true
                    compact: true
                    onClicked: {
                        searchInput.text = ""
                        commandPalette.query = ""
                        searchInput.forceActiveFocus()
                    }
                }

                WfButton {
                    objectName: "paletteHelpButton"
                    iconName: "help"
                    subtle: true
                    tooltipText: qsTr("Keyboard shortcuts")
                    shortcutHint: "F1"
                    onClicked: help.opened ? help.close() : help.open()
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.09)
            }
        }

        // Category filter strip.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 42
            color: theme.background

            Flickable {
                id: catFlick
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                contentWidth: Math.max(width, catGroup.implicitWidth)
                contentHeight: height
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                flickableDirection: Flickable.HorizontalFlick

                WfToolGroup {
                    id: catGroup
                    anchors.verticalCenter: parent.verticalCenter
                    WfButton { objectName: "cat_all"; compact: true; subtle: true; text: qsTr("All"); selected: commandPalette.categoryFilter === "all"; onClicked: commandPalette.categoryFilter = "all" }
                    WfButton { objectName: "cat_clipboard"; compact: true; subtle: true; text: qsTr("Clipboard & Text"); selected: commandPalette.categoryFilter === "clipboard-text"; onClicked: commandPalette.categoryFilter = "clipboard-text" }
                    WfButton { objectName: "cat_files"; compact: true; subtle: true; text: qsTr("Files"); selected: commandPalette.categoryFilter === "files"; onClicked: commandPalette.categoryFilter = "files" }
                    WfButton { objectName: "cat_windows"; compact: true; subtle: true; text: qsTr("Windows"); selected: commandPalette.categoryFilter === "windows"; onClicked: commandPalette.categoryFilter = "windows" }
                    WfButton { objectName: "cat_input"; compact: true; subtle: true; text: qsTr("Input"); selected: commandPalette.categoryFilter === "input"; onClicked: commandPalette.categoryFilter = "input" }
                    WfButton { objectName: "cat_displays"; compact: true; subtle: true; text: qsTr("Displays"); selected: commandPalette.categoryFilter === "displays"; onClicked: commandPalette.categoryFilter = "displays" }
                    WfButton { objectName: "cat_system"; compact: true; subtle: true; text: qsTr("System & Settings"); selected: commandPalette.categoryFilter === "system-settings"; onClicked: commandPalette.categoryFilter = "system-settings" }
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
                objectName: "paletteList"
                anchors.fill: parent
                anchors.margins: 14
                clip: true
                spacing: 6
                model: commandPalette.results
                currentIndex: commandPalette.selectedIndex
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                delegate: WfCard {
                    id: rowCard
                    required property var modelData
                    required property int index
                    readonly property bool selected: rowCard.index === commandPalette.selectedIndex
                    width: list.width
                    height: Math.max(56, rowCols.implicitHeight + 18)
                    accented: rowCard.selected

                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: commandPalette.selectedIndex = rowCard.index
                        onDoubleClicked: {
                            commandPalette.selectedIndex = rowCard.index
                            commandPalette.activateSelected()
                        }
                    }

                    RowLayout {
                        id: rowCols
                        anchors.fill: parent
                        anchors.leftMargin: 14
                        anchors.rightMargin: 14
                        spacing: 12

                        WfIcon {
                            visible: !!rowCard.modelData.favorite
                            name: "star"
                            size: 14
                            color: theme.accent
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                color: theme.foreground
                                text: rowCard.modelData.title || ""
                                elide: Text.ElideRight
                            }

                            Label {
                                Layout.fillWidth: true
                                textFormat: Text.PlainText
                                font.pixelSize: 12
                                color: theme.foreground
                                opacity: 0.65
                                text: rowCard.modelData.summary || ""
                                elide: Text.ElideRight
                            }
                        }

                        Rectangle {
                            visible: (rowCard.modelData.categoryName || "").length > 0
                            implicitWidth: catBadge.implicitWidth + 14
                            implicitHeight: 22
                            radius: Math.min(4, theme.radius)
                            color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.06)

                            Label {
                                id: catBadge
                                anchors.centerIn: parent
                                text: rowCard.modelData.categoryName || ""
                                textFormat: Text.PlainText
                                font.pixelSize: 11
                                color: theme.foreground
                                opacity: 0.72
                            }
                        }

                        Row {
                            spacing: 5

                            Rectangle {
                                anchors.verticalCenter: parent.verticalCenter
                                width: 6
                                height: 6
                                radius: 3
                                color: rowCard.modelData.ready
                                    ? (theme.colors.green || theme.accent)
                                    : (rowCard.modelData.executablesAvailable
                                        ? (theme.colors.yellow || "#e0af68")
                                        : (theme.colors.red || "#ef4444"))
                            }

                            Label {
                                anchors.verticalCenter: parent.verticalCenter
                                textFormat: Text.PlainText
                                font.pixelSize: 11
                                color: theme.foreground
                                opacity: rowCard.modelData.ready ? 0.78 : 0.6
                                text: rowCard.modelData.ready
                                    ? qsTr("Ready")
                                    : (rowCard.modelData.executablesAvailable ? qsTr("Limited") : qsTr("Unavailable"))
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
                visible: commandPalette.results.length === 0
                text: qsTr("No commands matched your search.")
            }
        }

        WfStatusBar {
            statusText: qsTr("Commands: %1").arg(commandPalette.results.length)
            statusTone: commandPalette.results.length > 0 ? "active" : "idle"
            message: commandPalette.message

            WfButton {
                objectName: "favoriteCommandButton"
                iconName: "star"
                compact: true
                subtle: true
                text: qsTr("Toggle favorite")
                shortcutHint: "Ctrl+D"
                enabled: commandPalette.results.length > 0 && !(commandPalette.results[commandPalette.selectedIndex].id || "").startsWith("instant:")
                onClicked: commandPalette.toggleFavoriteSelected()
            }

            WfButton {
                objectName: "runCommandButton"
                iconName: "play"
                compact: true
                primary: true
                text: qsTr("Run selected")
                shortcutHint: "Enter"
                enabled: commandPalette.results.length > 0
                onClicked: commandPalette.activateSelected()
            }
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rtl
        heading: qsTr("Magpie shortcuts")
        summary: qsTr("Search Westfarthing tools, direct actions, and Omarchy entry points. Prefix an arithmetic expression with = (for example = 1920 * 1080) or enter a #HEX color to evaluate and copy immediately.")
        shortcuts: [
            { keys: "Up / Down", action: qsTr("Select command") },
            { keys: "Enter", action: qsTr("Run selected") },
            { keys: "Ctrl+D", action: qsTr("Toggle favorite") },
            { keys: "Ctrl+F", action: qsTr("Focus search") },
            { keys: "Ctrl+R", action: qsTr("Refresh") },
            { keys: "F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Escape / Ctrl+W", action: qsTr("Close") }
        ]
    }

    Shortcut { sequence: "Ctrl+F"; enabled: !help.opened; onActivated: searchInput.forceActiveFocus() }
    Shortcut { sequence: "Ctrl+D"; enabled: !help.opened && commandPalette.results.length > 0; onActivated: commandPalette.toggleFavoriteSelected() }
    Shortcut { sequence: "Ctrl+R"; enabled: !help.opened; onActivated: commandPalette.refresh() }
    Shortcut { sequence: "Ctrl+W"; enabled: !help.opened; onActivated: win.close() }
    Shortcut { sequence: "Escape"; enabled: !help.opened; onActivated: { if (searchInput.text.length > 0) { searchInput.text = ""; commandPalette.query = "" } else win.close() } }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
}
