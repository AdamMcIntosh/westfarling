import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1080; height: 780
    minimumWidth: 860; minimumHeight: 700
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
    onClosing: function(event) { if (colorTools.busy) { event.accepted = false; colorTools.cancel() } }
    Connections {
        target: colorTools
        function onChanged() {
            if (colorTools.picking) { win.hiddenForPicker = true; win.hide() }
            else if (win.hiddenForPicker) { win.hiddenForPicker = false; win.show(); win.raise(); win.requestActivate() }
        }
    }
    function nameDialog(action) { nameAction = action; paletteField.text = action === "rename" ? paletteName : ""; naming.open() }
    function confirmDelete(action) { deleteAction = action; removal.open() }
    Shortcut { sequence: "Ctrl+P"; enabled: !colorTools.busy; onActivated: colorTools.pick() }
    Shortcut { sequence: "Ctrl+Shift+C"; enabled: !colorTools.busy && colorTools.selected.length > 0; onActivated: colorTools.copy("hex") }
    Shortcut { sequence: "Ctrl+N"; enabled: !colorTools.busy; onActivated: win.nameDialog("create") }
    Shortcut { sequence: "F5"; enabled: !colorTools.busy; onActivated: colorTools.reload() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 24; spacing: 12
            Label { text: qsTr("Chameleon — Color Picker"); font.pixelSize: 24; font.bold: true; Layout.fillWidth: true; wrapMode: Text.Wrap }
            Label { text: qsTr("Pick a screen color, copy its value, and keep palettes for later."); Layout.fillWidth: true; wrapMode: Text.Wrap }
            RowLayout {
                Button { text: qsTr("Pick screen color"); enabled: !colorTools.busy; onClicked: colorTools.pick(); Material.roundedScale: theme.radius }
                TextField {
                    id: hex; objectName: "colorHex"
                    Layout.fillWidth: true; placeholderText: qsTr("HEX color, e.g. #7AA2F7")
                    maximumLength: 7; enabled: !colorTools.busy
                    onAccepted: colorTools.remember(text)
                    Material.roundedScale: theme.radius
                }
                Button { text: qsTr("Add color"); enabled: !colorTools.busy; onClicked: colorTools.remember(hex.text); Material.roundedScale: theme.radius }
                Button { text: qsTr("Help"); onClicked: help.open(); Material.roundedScale: theme.radius }
            }
            RowLayout {
                spacing: 16
                Rectangle {
                    Layout.preferredWidth: 72; Layout.preferredHeight: 72
                    color: colorTools.selected || "transparent"; radius: theme.radius
                    border.width: 1; border.color: theme.foreground
                    Accessible.name: colorTools.selected
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Label { text: colorTools.selected || qsTr("Choose a color to see its values."); Layout.fillWidth: true; font.bold: true; wrapMode: Text.Wrap }
                    Flow {
                        Layout.fillWidth: true; spacing: 8
                        Repeater {
                            model: ["hex", "rgb", "hsl"]
                            Button {
                                required property string modelData
                                text: colorTools.formats[modelData] || modelData.toUpperCase()
                                enabled: !colorTools.busy && colorTools.selected.length > 0
                                onClicked: colorTools.copy(modelData)
                                Accessible.name: qsTr("Copy %1").arg(modelData.toUpperCase())
                                Material.roundedScale: theme.radius
                            }
                        }
                    }
                }
            }
            Label { text: qsTr("Click a value to copy it. HSL values are rounded; HEX and RGB preserve the picked color."); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.8 }
            RowLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; spacing: 24
                ColumnLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                    Label { text: qsTr("Recent colors"); font.bold: true }
                    ListView {
                        id: recent; objectName: "colorHistory"
                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                        model: colorTools.history; spacing: 4
                        ScrollBar.vertical: ScrollBar {}
                        delegate: ItemDelegate {
                            required property string modelData
                            width: ListView.view.width
                            text: modelData
                            enabled: !colorTools.busy
                            highlighted: modelData === colorTools.selected
                            onClicked: colorTools.select(modelData)
                            contentItem: RowLayout {
                                Rectangle { Layout.preferredWidth: 28; Layout.preferredHeight: 28; color: modelData; border.width: 1; border.color: theme.foreground; radius: Math.min(4, theme.radius) }
                                Label { text: modelData; Layout.fillWidth: true }
                            }
                            Material.roundedScale: theme.radius
                        }
                        Label { anchors.centerIn: parent; width: parent.width - 16; visible: recent.count === 0; text: qsTr("Pick or add your first color. The latest 100 distinct colors appear here."); wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter }
                    }
                    RowLayout {
                        Button { text: qsTr("Refresh"); enabled: !colorTools.busy; onClicked: colorTools.reload(); Material.roundedScale: theme.radius }
                        Button { text: qsTr("Clear history"); enabled: !colorTools.busy && recent.count > 0; onClicked: win.confirmDelete("history"); Material.roundedScale: theme.radius }
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                    Label { text: qsTr("Named palettes"); font.bold: true }
                    ComboBox {
                        id: paletteList; objectName: "colorPalette"
                        Layout.fillWidth: true; enabled: !colorTools.busy
                        model: colorTools.palettes.map(function(p) { return p.name })
                        currentIndex: model.indexOf(win.paletteName)
                        displayText: currentIndex >= 0 ? currentText : qsTr("Choose a palette…")
                        onActivated: win.paletteName = currentText
                        Material.roundedScale: theme.radius
                    }
                    RowLayout {
                        Button { text: qsTr("New"); enabled: !colorTools.busy; onClicked: win.nameDialog("create"); Material.roundedScale: theme.radius }
                        Button { text: qsTr("Rename"); enabled: !colorTools.busy && !!win.chosenPalette; onClicked: win.nameDialog("rename"); Material.roundedScale: theme.radius }
                        Button { text: qsTr("Delete"); enabled: !colorTools.busy && !!win.chosenPalette; onClicked: win.confirmDelete("palette"); Material.roundedScale: theme.radius }
                    }
                    ListView {
                        id: saved; objectName: "paletteColors"
                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                        model: win.chosenPalette ? win.chosenPalette.colors : []; spacing: 4
                        ScrollBar.vertical: ScrollBar {}
                        delegate: ItemDelegate {
                            required property string modelData
                            width: ListView.view.width; text: modelData
                            enabled: !colorTools.busy
                            highlighted: modelData === colorTools.selected
                            onClicked: colorTools.select(modelData)
                            contentItem: RowLayout {
                                Rectangle { Layout.preferredWidth: 28; Layout.preferredHeight: 28; color: modelData; border.width: 1; border.color: theme.foreground; radius: Math.min(4, theme.radius) }
                                Label { text: modelData; Layout.fillWidth: true }
                            }
                            Material.roundedScale: theme.radius
                        }
                        Label { anchors.centerIn: parent; width: parent.width - 16; visible: saved.count === 0; text: qsTr("Create or choose a palette, then add the selected color."); wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter }
                    }
                    Flow {
                        Layout.fillWidth: true; spacing: 8
                        Button { text: qsTr("Add selected"); enabled: !colorTools.busy && !!win.chosenPalette && colorTools.selected.length > 0; onClicked: colorTools.addToPalette(win.paletteName); Material.roundedScale: theme.radius }
                        Button { text: qsTr("Remove selected"); enabled: !colorTools.busy && !!win.chosenPalette && win.chosenPalette.colors.indexOf(colorTools.selected) >= 0; onClicked: win.confirmDelete("color"); Material.roundedScale: theme.radius }
                    }
                }
            }
            Label { text: colorTools.message; visible: text.length > 0; textFormat: Text.PlainText; Layout.fillWidth: true; wrapMode: Text.Wrap }
        }
    }
    Dialog {
        id: naming; objectName: "paletteNaming"
        anchors.centerIn: Overlay.overlay; width: Math.min(win.width - 48, 520)
        modal: true; focus: true
        title: win.nameAction === "create" ? qsTr("New palette") : qsTr("Rename palette")
        standardButtons: Dialog.Ok | Dialog.Cancel
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.radius }
        Material.roundedScale: theme.radius
        contentItem: TextField { id: paletteField; objectName: "paletteNameField"; placeholderText: qsTr("Palette name"); maximumLength: 64; onAccepted: naming.accept(); Material.roundedScale: theme.radius; LayoutMirroring.enabled: win.rightToLeft }
        onOpened: paletteField.forceActiveFocus()
        onAccepted: {
            if (win.nameAction === "create") colorTools.createPalette(paletteField.text)
            else colorTools.renamePalette(win.paletteName, paletteField.text)
            win.paletteName = paletteField.text.trim()
        }
        Component.onCompleted: { footer.LayoutMirroring.enabled = win.rightToLeft; footer.LayoutMirroring.childrenInherit = true }
    }
    Dialog {
        id: removal; objectName: "colorRemoval"
        anchors.centerIn: Overlay.overlay; width: Math.min(win.width - 48, 540)
        modal: true; focus: true; title: qsTr("Remove saved colors?")
        standardButtons: Dialog.Ok | Dialog.Cancel
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.radius }
        Material.roundedScale: theme.radius
        contentItem: Label {
            text: win.deleteAction === "history" ? qsTr("Clear recent colors? Your named palettes will be kept.") : win.deleteAction === "palette" ? qsTr("Delete palette “%1” and its saved colors?").arg(win.paletteName) : qsTr("Remove %1 from palette “%2”?").arg(colorTools.selected).arg(win.paletteName)
            textFormat: Text.PlainText; wrapMode: Text.Wrap; LayoutMirroring.enabled: win.rightToLeft
        }
        onAccepted: {
            if (win.deleteAction === "history") colorTools.clearHistory()
            else if (win.deleteAction === "palette") colorTools.deletePalette(win.paletteName)
            else colorTools.removeFromPalette(win.paletteName, colorTools.selected)
        }
        Component.onCompleted: { footer.LayoutMirroring.enabled = win.rightToLeft; footer.LayoutMirroring.childrenInherit = true }
    }
    Dialog {
        id: help; objectName: "colorsHelp"
        anchors.centerIn: Overlay.overlay; width: Math.min(win.width - 48, 600)
        modal: true; focus: true; title: qsTr("Color picker help")
        standardButtons: Dialog.Close
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.radius }
        Material.roundedScale: theme.radius
        contentItem: Label {
            text: qsTr("Ctrl+P: pick screen color\nCtrl+Shift+C: copy HEX\nCtrl+N: new palette\nF5: refresh saved colors\nCtrl+W / Ctrl+Q: close tool\nF1: help\n\nThe window hides while Hyprpicker is active. Escape cancels picking. Picking saves the color to history; copying is a separate action. Colors are opaque, six-digit HEX values. HSL is rounded to whole degrees and percentages.\n\nHistory keeps 100 distinct colors. Save up to 32 palettes with 128 colors each. Changes are saved automatically. Refresh to see another window's changes. Clearing history keeps your named palettes.")
            wrapMode: Text.Wrap; LayoutMirroring.enabled: win.rightToLeft
        }
        Component.onCompleted: { footer.LayoutMirroring.enabled = win.rightToLeft; footer.LayoutMirroring.childrenInherit = true }
    }
}
