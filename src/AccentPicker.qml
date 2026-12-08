import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 880
    height: 660
    minimumWidth: 660
    minimumHeight: 460
    visible: true
    title: qsTr("Lark — Accent Picker")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    property string selection: ""
    property int viewIndex: 0
    readonly property var rows: accentPicker.results
    readonly property int selectedIndex: {
        for (let i = 0; i < rows.length; ++i)
            if (rows[i].character === selection)
                return i
        return rows.length ? 0 : -1
    }
    readonly property var selected: selectedIndex >= 0 ? rows[selectedIndex] : ({})

    onClosing: function(event) {
        if (accentPicker.busy) {
            event.accepted = false
            accentPicker.cancel()
        }
    }

    function step(delta) {
        if (rows.length) {
            const index = (selectedIndex + delta + rows.length) % rows.length
            selection = rows[index].character
            list.positionViewAtIndex(index, ListView.Contain)
        }
    }
    function copySelected() {
        if (selectedIndex >= 0)
            accentPicker.copy(selected.character)
    }
    function switchView(idx) {
        win.viewIndex = idx
        win.selection = ""
        accentPicker.setView(idx)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        WfTopBar {
            iconName: "keyboard"
            title: qsTr("Lark")

            WfTextField {
                id: search
                objectName: "accentSearch"
                Layout.fillWidth: true
                Layout.minimumWidth: 180
                implicitHeight: 32
                placeholderText: qsTr("Search a letter, accent, character or U+ code")
                Accessible.name: qsTr("Search a letter, accent, character or U+ code")
                maximumLength: 100
                onTextEdited: {
                    win.selection = ""
                    accentPicker.search(text)
                }
            }

            WfToolGroup {
                WfButton {
                    compact: true
                    subtle: true
                    text: qsTr("All characters")
                    selected: win.viewIndex === 0
                    onClicked: win.switchView(0)
                }
                WfButton {
                    compact: true
                    subtle: true
                    text: qsTr("Favorites")
                    selected: win.viewIndex === 1
                    onClicked: win.switchView(1)
                }
                WfButton {
                    compact: true
                    subtle: true
                    text: qsTr("Recent")
                    selected: win.viewIndex === 2
                    onClicked: win.switchView(2)
                }
            }

            WfButton {
                iconName: "refresh"
                subtle: true
                compact: true
                tooltipText: qsTr("Reload saved lists")
                enabled: !accentPicker.busy
                onClicked: accentPicker.reload()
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

            ListView {
                id: list
                objectName: "accentResults"
                anchors.fill: parent
                anchors.margins: 14
                clip: true
                spacing: 6
                currentIndex: win.selectedIndex
                model: win.rows
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                delegate: WfCard {
                    id: charCard
                    required property var modelData
                    required property int index
                    readonly property bool activeRow: charCard.index === win.selectedIndex
                    width: list.width
                    height: 64
                    accented: charCard.activeRow

                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: win.selection = charCard.modelData.character
                        onDoubleClicked: accentPicker.copy(charCard.modelData.character)
                    }

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        spacing: 14

                        Rectangle {
                            Layout.preferredWidth: 44
                            Layout.preferredHeight: 44
                            radius: Math.min(4, theme.radius)
                            color: charCard.activeRow
                                ? theme.accent
                                : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, theme.light ? 0.065 : 0.06)

                            Label {
                                anchors.centerIn: parent
                                text: charCard.modelData.character
                                textFormat: Text.PlainText
                                font.pixelSize: 24
                                font.weight: Font.DemiBold
                                color: charCard.activeRow ? theme.accentForeground : theme.foreground
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2

                            Label {
                                Layout.fillWidth: true
                                text: charCard.modelData.name + " · " + charCard.modelData.codepoint
                                textFormat: Text.PlainText
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                color: theme.foreground
                                maximumLineCount: 1
                                elide: Text.ElideRight
                            }

                            Label {
                                Layout.fillWidth: true
                                text: charCard.modelData.compose
                                    ? qsTr("Compose → %1").arg(charCard.modelData.compose)
                                    : qsTr("No Compose hint in the reference table")
                                textFormat: Text.PlainText
                                font.pixelSize: 12
                                color: theme.foreground
                                opacity: 0.65
                                maximumLineCount: 1
                                elide: Text.ElideRight
                            }
                        }

                        WfButton {
                            iconName: "star"
                            compact: true
                            subtle: !charCard.modelData.favorite
                            selected: !!charCard.modelData.favorite
                            tooltipText: charCard.modelData.favorite ? qsTr("Remove favorite") : qsTr("Add favorite")
                            Accessible.name: charCard.modelData.favorite ? qsTr("Remove favorite") : qsTr("Add favorite")
                            enabled: !accentPicker.busy
                            onClicked: {
                                win.selection = charCard.modelData.character
                                accentPicker.toggleFavorite(charCard.modelData.character)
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
                visible: !win.rows.length
                text: qsTr("No matching characters. Try a letter such as e, an accent such as acute, or another list.")
            }
        }

        WfStatusBar {
            statusText: accentPicker.busy ? qsTr("Working…") : (win.selected.character ? win.selected.character : qsTr("Idle"))
            statusTone: win.selectedIndex >= 0 ? "active" : "idle"
            message: accentPicker.message

            WfButton {
                visible: accentPicker.busy
                iconName: "stop"
                compact: true
                danger: true
                text: qsTr("Cancel copy")
                onClicked: accentPicker.cancel()
            }

            WfButton {
                visible: win.viewIndex === 2
                iconName: "clear"
                compact: true
                subtle: true
                danger: true
                text: qsTr("Clear recent")
                enabled: !accentPicker.busy
                onClicked: clearRecent.open()
            }

            WfButton {
                iconName: "copy"
                compact: true
                primary: true
                text: qsTr("Copy character")
                shortcutHint: "Enter"
                enabled: !accentPicker.busy && win.selectedIndex >= 0
                onClicked: win.copySelected()
            }
        }
    }

    WfDialog {
        id: clearRecent
        title: qsTr("Clear recent characters?")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            text: qsTr("Favorites and clipboard contents are kept.")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rtl
        }
        onAccepted: accentPicker.clearRecent()
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rtl
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rtl
        heading: qsTr("Lark shortcuts and Compose")
        summary: qsTr("Find Latin accents and ligatures with their Compose sequences. Omarchy's default Shift+Caps Lock starts Compose when enabled; Copy replaces the clipboard only when requested.")
        shortcuts: [
            { keys: "Up / Down", action: qsTr("Select a character") },
            { keys: "Enter", action: qsTr("Copy character") },
            { keys: "Ctrl+D", action: qsTr("Toggle favorite") },
            { keys: "Ctrl+F", action: qsTr("Focus search") },
            { keys: "F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Escape / Ctrl+W", action: qsTr("Close") }
        ]
    }

    Shortcut { sequence: "Down"; enabled: !help.opened && !clearRecent.opened; onActivated: win.step(1) }
    Shortcut { sequence: "Up"; enabled: !help.opened && !clearRecent.opened; onActivated: win.step(-1) }
    Shortcut { sequence: "Return"; enabled: !help.opened && !clearRecent.opened; onActivated: win.copySelected() }
    Shortcut { sequence: "Ctrl+D"; enabled: win.selectedIndex >= 0 && !accentPicker.busy && !help.opened; onActivated: accentPicker.toggleFavorite(win.selected.character) }
    Shortcut { sequence: "Ctrl+F"; onActivated: search.forceActiveFocus() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Escape"; enabled: !help.opened && !clearRecent.opened; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }

    Component.onCompleted: search.forceActiveFocus()
}
