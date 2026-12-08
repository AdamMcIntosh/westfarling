import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1060
    height: 760
    minimumWidth: 780
    minimumHeight: 620
    visible: true
    title: qsTr("Chameleon — Color Picker")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property bool hiddenForPicker: false
    property string paletteName: ""
    property string nameAction: "create"
    property string deleteAction: ""
    readonly property var chosenPalette: colorTools.palettes.find(function(p) { return p.name === win.paletteName })

    Component.onCompleted: colorTools.reload()
    onClosing: function(event) {
        if (colorTools.busy) {
            event.accepted = false
            colorTools.cancel()
        }
    }

    Connections {
        target: colorTools
        function onChanged() {
            if (colorTools.picking) {
                win.hiddenForPicker = true
                win.hide()
            } else if (win.hiddenForPicker) {
                win.hiddenForPicker = false
                win.show()
                win.raise()
                win.requestActivate()
            }
        }
    }

    function nameDialog(action) {
        nameAction = action
        paletteField.text = action === "rename" ? paletteName : ""
        naming.open()
    }
    function confirmDelete(action) {
        deleteAction = action
        removal.open()
    }

    Shortcut { sequence: "Ctrl+P"; enabled: !colorTools.busy && !naming.opened && !removal.opened && !help.opened; onActivated: colorTools.pick() }
    Shortcut { sequence: "Ctrl+Shift+C"; enabled: !colorTools.busy && colorTools.selected.length > 0 && !naming.opened && !removal.opened && !help.opened; onActivated: colorTools.copy("hex") }
    Shortcut { sequence: "Ctrl+N"; enabled: !colorTools.busy && !naming.opened && !removal.opened && !help.opened; onActivated: win.nameDialog("create") }
    Shortcut { sequence: "F5"; enabled: !colorTools.busy && !naming.opened && !removal.opened && !help.opened; onActivated: colorTools.reload() }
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
                iconName: "droplet"
                title: qsTr("Chameleon")

                WfButton {
                    iconName: "crosshair"
                    text: qsTr("Pick screen color")
                    shortcutHint: "Ctrl+P"
                    primary: true
                    enabled: !colorTools.busy
                    onClicked: colorTools.pick()
                }

                WfTextField {
                    id: hex
                    objectName: "colorHex"
                    Layout.preferredWidth: 190
                    implicitHeight: 32
                    placeholderText: qsTr("HEX color, e.g. #7AA2F7")
                    maximumLength: 7
                    enabled: !colorTools.busy
                    onAccepted: colorTools.remember(text)
                }

                WfButton {
                    iconName: "plus"
                    text: qsTr("Add color")
                    enabled: !colorTools.busy
                    onClicked: colorTools.remember(hex.text)
                }

                Item { Layout.fillWidth: true }

                WfButton {
                    iconName: "refresh"
                    subtle: true
                    tooltipText: qsTr("Refresh")
                    shortcutHint: "F5"
                    enabled: !colorTools.busy
                    onClicked: colorTools.reload()
                }

                WfButton {
                    iconName: "help"
                    subtle: true
                    tooltipText: qsTr("Keyboard shortcuts")
                    shortcutHint: "F1"
                    onClicked: help.opened ? help.close() : help.open()
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.margins: 16
                spacing: 14

                WfCard {
                    Layout.fillWidth: true
                    implicitHeight: swatchRow.implicitHeight + 28
                    accented: colorTools.selected.length > 0

                    RowLayout {
                        id: swatchRow
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 16

                        Rectangle {
                            Layout.preferredWidth: 56
                            Layout.preferredHeight: 56
                            radius: Math.min(6, theme.radius)
                            color: colorTools.selected.length > 0
                                ? colorTools.selected
                                : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.06)
                            border.width: 1
                            border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.22)
                            Accessible.name: colorTools.selected

                            WfIcon {
                                visible: colorTools.selected.length === 0
                                anchors.centerIn: parent
                                name: "droplet"
                                size: 20
                                color: theme.foreground
                                opacity: 0.4
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            Label {
                                Layout.fillWidth: true
                                text: colorTools.selected || qsTr("Choose a color to see its values.")
                                textFormat: Text.PlainText
                                font.pixelSize: 16
                                font.weight: Font.DemiBold
                                color: theme.foreground
                                wrapMode: Text.Wrap
                            }

                            Flow {
                                Layout.fillWidth: true
                                spacing: 8

                                Repeater {
                                    model: ["hex", "rgb", "hsl"]
                                    WfButton {
                                        required property string modelData
                                        iconName: "copy"
                                        compact: true
                                        text: colorTools.formats[modelData] || modelData.toUpperCase()
                                        tooltipText: qsTr("Copy %1").arg(modelData.toUpperCase())
                                        enabled: !colorTools.busy && colorTools.selected.length > 0
                                        onClicked: colorTools.copy(modelData)
                                        Accessible.name: qsTr("Copy %1").arg(modelData.toUpperCase())
                                    }
                                }
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 14

                    WfCard {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredWidth: 1

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 10

                            RowLayout {
                                Layout.fillWidth: true

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Recent colors")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                }

                                WfButton {
                                    iconName: "clear"
                                    compact: true
                                    subtle: true
                                    danger: true
                                    text: qsTr("Clear history")
                                    enabled: !colorTools.busy && recent.count > 0
                                    onClicked: win.confirmDelete("history")
                                }
                            }

                            ListView {
                                id: recent
                                objectName: "colorHistory"
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                model: colorTools.history
                                spacing: 4
                                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                                delegate: Rectangle {
                                    id: histRow
                                    required property string modelData
                                    readonly property bool selected: histRow.modelData === colorTools.selected
                                    width: ListView.view.width
                                    height: 38
                                    radius: Math.min(4, theme.radius)
                                    color: histRow.selected
                                        ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                                        : (histMouse.containsMouse ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.06) : "transparent")
                                    border.width: histRow.selected ? 1 : 0
                                    border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 10
                                        spacing: 10

                                        Rectangle {
                                            Layout.preferredWidth: 20
                                            Layout.preferredHeight: 20
                                            radius: 10
                                            color: histRow.modelData
                                            border.width: 1
                                            border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.25)
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            text: histRow.modelData
                                            textFormat: Text.PlainText
                                            font.pixelSize: 13
                                            font.weight: histRow.selected ? Font.DemiBold : Font.Normal
                                            color: theme.foreground
                                        }
                                    }

                                    MouseArea {
                                        id: histMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        enabled: !colorTools.busy
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: colorTools.select(histRow.modelData)
                                    }
                                }

                                Label {
                                    anchors.centerIn: parent
                                    width: parent.width - 24
                                    visible: recent.count === 0
                                    text: qsTr("Pick or add your first color. The latest 100 distinct colors appear here.")
                                    textFormat: Text.PlainText
                                    wrapMode: Text.Wrap
                                    horizontalAlignment: Text.AlignHCenter
                                    font.pixelSize: 13
                                    color: theme.foreground
                                    opacity: 0.55
                                }
                            }
                        }
                    }

                    WfCard {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.preferredWidth: 1

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 10

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 6

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Named palettes")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                }

                                WfToolGroup {
                                    WfButton {
                                        iconName: "plus"
                                        compact: true
                                        subtle: true
                                        text: qsTr("New")
                                        shortcutHint: "Ctrl+N"
                                        enabled: !colorTools.busy
                                        onClicked: win.nameDialog("create")
                                    }
                                    WfButton {
                                        iconName: "pen"
                                        compact: true
                                        subtle: true
                                        tooltipText: qsTr("Rename")
                                        enabled: !colorTools.busy && !!win.chosenPalette
                                        onClicked: win.nameDialog("rename")
                                    }
                                    WfButton {
                                        iconName: "clear"
                                        compact: true
                                        subtle: true
                                        danger: true
                                        tooltipText: qsTr("Delete")
                                        enabled: !colorTools.busy && !!win.chosenPalette
                                        onClicked: win.confirmDelete("palette")
                                    }
                                }
                            }

                            WfComboBox {
                                id: paletteList
                                objectName: "colorPalette"
                                Layout.fillWidth: true
                                enabled: !colorTools.busy
                                model: colorTools.palettes.map(function(p) { return p.name })
                                currentIndex: model.indexOf(win.paletteName)
                                displayText: currentIndex >= 0 ? currentText : qsTr("Choose a palette…")
                                onActivated: win.paletteName = currentText
                            }

                            ListView {
                                id: saved
                                objectName: "paletteColors"
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                model: win.chosenPalette ? win.chosenPalette.colors : []
                                spacing: 4
                                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                                delegate: Rectangle {
                                    id: palRow
                                    required property string modelData
                                    readonly property bool selected: palRow.modelData === colorTools.selected
                                    width: ListView.view.width
                                    height: 38
                                    radius: Math.min(4, theme.radius)
                                    color: palRow.selected
                                        ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                                        : (palMouse.containsMouse ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.06) : "transparent")
                                    border.width: palRow.selected ? 1 : 0
                                    border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)

                                    RowLayout {
                                        anchors.fill: parent
                                        anchors.leftMargin: 10
                                        anchors.rightMargin: 10
                                        spacing: 10

                                        Rectangle {
                                            Layout.preferredWidth: 20
                                            Layout.preferredHeight: 20
                                            radius: 10
                                            color: palRow.modelData
                                            border.width: 1
                                            border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.25)
                                        }

                                        Label {
                                            Layout.fillWidth: true
                                            text: palRow.modelData
                                            textFormat: Text.PlainText
                                            font.pixelSize: 13
                                            font.weight: palRow.selected ? Font.DemiBold : Font.Normal
                                            color: theme.foreground
                                        }
                                    }

                                    MouseArea {
                                        id: palMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        enabled: !colorTools.busy
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: colorTools.select(palRow.modelData)
                                    }
                                }

                                Label {
                                    anchors.centerIn: parent
                                    width: parent.width - 24
                                    visible: saved.count === 0
                                    text: qsTr("Create or choose a palette, then add the selected color.")
                                    textFormat: Text.PlainText
                                    wrapMode: Text.Wrap
                                    horizontalAlignment: Text.AlignHCenter
                                    font.pixelSize: 13
                                    color: theme.foreground
                                    opacity: 0.55
                                }
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8

                                WfButton {
                                    iconName: "plus"
                                    compact: true
                                    text: qsTr("Add selected")
                                    enabled: !colorTools.busy && !!win.chosenPalette && colorTools.selected.length > 0
                                    onClicked: colorTools.addToPalette(win.paletteName)
                                }

                                WfButton {
                                    iconName: "minus"
                                    compact: true
                                    danger: true
                                    text: qsTr("Remove selected")
                                    enabled: !colorTools.busy && !!win.chosenPalette && win.chosenPalette.colors.indexOf(colorTools.selected) >= 0
                                    onClicked: win.confirmDelete("color")
                                }
                            }
                        }
                    }
                }
            }

            WfStatusBar {
                statusText: colorTools.busy ? qsTr("Working…") : qsTr("Ready")
                statusTone: colorTools.selected.length > 0 ? "active" : "idle"
                message: colorTools.message
            }
        }
    }

    WfDialog {
        id: naming
        objectName: "paletteNaming"
        title: win.nameAction === "create" ? qsTr("New palette") : qsTr("Rename palette")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: WfTextField {
            id: paletteField
            objectName: "paletteNameField"
            placeholderText: qsTr("Palette name")
            maximumLength: 64
            onAccepted: naming.accept()
            LayoutMirroring.enabled: win.rightToLeft
        }
        onOpened: paletteField.forceActiveFocus()
        onAccepted: {
            if (win.nameAction === "create")
                colorTools.createPalette(paletteField.text)
            else
                colorTools.renamePalette(win.paletteName, paletteField.text)
            win.paletteName = paletteField.text.trim()
        }
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rightToLeft
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    WfDialog {
        id: removal
        objectName: "colorRemoval"
        title: qsTr("Remove saved colors?")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            text: win.deleteAction === "history"
                ? qsTr("Clear recent colors? Your named palettes will be kept.")
                : win.deleteAction === "palette"
                    ? qsTr("Delete palette “%1” and its saved colors?").arg(win.paletteName)
                    : qsTr("Remove %1 from palette “%2”?").arg(colorTools.selected).arg(win.paletteName)
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rightToLeft
        }
        onAccepted: {
            if (win.deleteAction === "history")
                colorTools.clearHistory()
            else if (win.deleteAction === "palette")
                colorTools.deletePalette(win.paletteName)
            else
                colorTools.removeFromPalette(win.paletteName, colorTools.selected)
        }
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rightToLeft
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    WfHelpOverlay {
        id: help
        objectName: "colorsHelp"
        rtl: win.rightToLeft
        heading: qsTr("Chameleon shortcuts")
        summary: qsTr("Chameleon hides while hyprpicker samples a screen pixel, stores up to 100 distinct recent colors, and organizes up to 32 named palettes (128 colors each). Click HEX, RGB, or HSL to copy.")
        shortcuts: [
            { keys: "Ctrl+P", action: qsTr("Pick screen color") },
            { keys: "Ctrl+Shift+C", action: qsTr("Copy HEX") },
            { keys: "Ctrl+N", action: qsTr("New palette") },
            { keys: "F5", action: qsTr("Refresh") },
            { keys: "F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Ctrl+W / Ctrl+Q", action: qsTr("Close") }
        ]
    }
}
