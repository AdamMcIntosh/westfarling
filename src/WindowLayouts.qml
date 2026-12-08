import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1140
    height: 800
    minimumWidth: 880
    minimumHeight: 640
    visible: true
    title: qsTr("Hermit Crab — Window Layouts")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    property int zone: 0
    property bool allowClose: false
    property string pendingFile: ""
    property string discardAction: ""
    readonly property var zones: windowLayouts.layout.zones || []
    readonly property var selectedZone: zone >= 0 && zone < zones.length ? zones[zone] : ({name: "", x: 0, y: 0, width: 10000, height: 10000})

    onZonesChanged: {
        if (zone >= zones.length)
            zone = Math.max(0, zones.length - 1)
    }
    onClosing: function(event) {
        if (windowLayouts.busy)
            event.accepted = false
        else if (windowLayouts.dirty && !allowClose) {
            event.accepted = false
            discardAction = "close"
            discard.open()
        }
    }

    function changeRect(field, value) {
        const z = win.selectedZone
        windowLayouts.setZoneRect(win.zone,
                                  field === "x" ? value : z.x,
                                  field === "y" ? value : z.y,
                                  field === "width" ? value : z.width,
                                  field === "height" ? value : z.height)
    }
    function reviewPlacement() {
        if (windowPicker.currentIndex >= 0 && monitorPicker.currentIndex >= 0)
            windowLayouts.preview(windowPicker.currentValue, monitorPicker.currentValue, win.zone)
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        WfTopBar {
            iconName: "grid"
            title: qsTr("Hermit Crab")

            WfComboBox {
                id: profiles
                Layout.preferredWidth: 165
                model: windowLayouts.profiles
                textRole: "name"
                valueRole: "file"
                enabled: !windowLayouts.busy
            }

            WfButton {
                compact: true
                text: qsTr("Load layout")
                enabled: !windowLayouts.busy && profiles.currentIndex >= 0
                onClicked: {
                    win.pendingFile = profiles.currentValue
                    if (windowLayouts.dirty) {
                        win.discardAction = "load"
                        discard.open()
                    } else {
                        windowLayouts.load(win.pendingFile)
                    }
                }
            }

            WfTextField {
                Layout.preferredWidth: 165
                implicitHeight: 32
                text: windowLayouts.layout.name
                placeholderText: qsTr("Layout name")
                maximumLength: 80
                enabled: !windowLayouts.busy
                onEditingFinished: windowLayouts.setName(text)
            }

            WfButton {
                iconName: "save"
                compact: true
                text: qsTr("Save new copy")
                shortcutHint: "Ctrl+S"
                enabled: !windowLayouts.busy
                onClicked: windowLayouts.save()
            }

            Item { Layout.fillWidth: true }

            WfToolGroup {
                WfButton { compact: true; subtle: true; text: qsTr("Two columns"); enabled: !windowLayouts.busy; onClicked: windowLayouts.preset(2, 1) }
                WfButton { compact: true; subtle: true; text: qsTr("Three columns"); enabled: !windowLayouts.busy; onClicked: windowLayouts.preset(3, 1) }
                WfButton { compact: true; subtle: true; text: qsTr("Four-zone grid"); enabled: !windowLayouts.busy; onClicked: windowLayouts.preset(2, 2) }
                WfButton { iconName: "plus"; compact: true; subtle: true; text: qsTr("Add zone"); enabled: !windowLayouts.busy && win.zones.length < 20; onClicked: { windowLayouts.addZone(); win.zone = win.zones.length - 1 } }
            }

            WfButton {
                iconName: "undo"
                subtle: true
                compact: true
                tooltipText: qsTr("Undo edit")
                shortcutHint: "Ctrl+Z"
                enabled: !windowLayouts.busy && windowLayouts.canUndoEdit
                onClicked: windowLayouts.undoEdit()
            }

            WfButton {
                iconName: "refresh"
                subtle: true
                compact: true
                tooltipText: qsTr("Refresh windows")
                shortcutHint: "Ctrl+R"
                enabled: !windowLayouts.busy
                onClicked: windowLayouts.refresh()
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

        // Target window & monitor selector strip.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 46
            color: theme.background

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 10

                WfComboBox {
                    id: windowPicker
                    Layout.fillWidth: true
                    model: windowLayouts.windows
                    textRole: "label"
                    valueRole: "address"
                    enabled: !windowLayouts.busy
                }

                WfComboBox {
                    id: monitorPicker
                    Layout.preferredWidth: 230
                    model: windowLayouts.monitors
                    textRole: "name"
                    valueRole: "name"
                    enabled: !windowLayouts.busy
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

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            // Left interactive zone artboard.
            WfStageBackdrop {
                id: previewSpace
                Layout.fillWidth: true
                Layout.fillHeight: true
                readonly property var area: monitorPicker.currentIndex >= 0
                    ? windowLayouts.monitors[monitorPicker.currentIndex].area
                    : ({width: 1600, height: 900})

                Rectangle {
                    id: canvas
                    objectName: "zoneCanvas"
                    anchors.centerIn: parent
                    width: Math.min(parent.width - 40, (parent.height - 40) * previewSpace.area.width / previewSpace.area.height)
                    height: width * previewSpace.area.height / previewSpace.area.width
                    color: theme.background
                    border.width: 1
                    border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.22)
                    clip: true
                    LayoutMirroring.enabled: false
                    LayoutMirroring.childrenInherit: true

                    Repeater {
                        model: win.zones
                        delegate: Rectangle {
                            id: tile
                            required property var modelData
                            required property int index
                            objectName: "layoutZone" + index
                            property var startRect: ({x: 0, y: 0, width: 0, height: 0})
                            property var commitRect: ({x: 0, y: 0, width: 0, height: 0})
                            readonly property real nx: moveDrag.active ? Math.max(0, Math.min(10000 - modelData.width, startRect.x + moveDrag.translation.x / canvas.width * 10000)) : modelData.x
                            readonly property real ny: moveDrag.active ? Math.max(0, Math.min(10000 - modelData.height, startRect.y + moveDrag.translation.y / canvas.height * 10000)) : modelData.y
                            readonly property real nw: resizeDrag.active ? Math.max(200, Math.min(10000 - modelData.x, startRect.width + resizeDrag.translation.x / canvas.width * 10000)) : modelData.width
                            readonly property real nh: resizeDrag.active ? Math.max(200, Math.min(10000 - modelData.y, startRect.height + resizeDrag.translation.y / canvas.height * 10000)) : modelData.height

                            x: nx / 10000 * canvas.width
                            y: ny / 10000 * canvas.height
                            width: nw / 10000 * canvas.width
                            height: nh / 10000 * canvas.height
                            color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, win.zone === index ? 0.28 : 0.1)
                            border.color: theme.accent
                            border.width: win.zone === index ? 2 : 1

                            Label {
                                anchors.centerIn: parent
                                width: Math.max(0, parent.width - 16)
                                horizontalAlignment: Text.AlignHCenter
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                textFormat: Text.PlainText
                                font.pixelSize: 13
                                font.weight: win.zone === tile.index ? Font.DemiBold : Font.Normal
                                color: theme.foreground
                                text: tile.modelData.name
                            }

                            TapHandler { onTapped: win.zone = tile.index }

                            DragHandler {
                                id: moveDrag
                                objectName: "zoneMoveDrag"
                                target: null
                                enabled: !windowLayouts.busy
                                onTranslationChanged: {
                                    if (active)
                                        tile.commitRect = {
                                            x: Math.round(Math.max(0, Math.min(10000 - tile.startRect.width, tile.startRect.x + translation.x / canvas.width * 10000))),
                                            y: Math.round(Math.max(0, Math.min(10000 - tile.startRect.height, tile.startRect.y + translation.y / canvas.height * 10000))),
                                            width: tile.startRect.width,
                                            height: tile.startRect.height
                                        }
                                }
                                onActiveChanged: {
                                    if (active) {
                                        win.zone = tile.index
                                        tile.startRect = {x: tile.modelData.x, y: tile.modelData.y, width: tile.modelData.width, height: tile.modelData.height}
                                        tile.commitRect = tile.startRect
                                    } else {
                                        windowLayouts.setZoneRect(tile.index, tile.commitRect.x, tile.commitRect.y, tile.commitRect.width, tile.commitRect.height)
                                    }
                                }
                            }

                            Rectangle {
                                width: 16
                                height: 16
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                color: theme.accent

                                DragHandler {
                                    id: resizeDrag
                                    objectName: "zoneResizeDrag"
                                    target: null
                                    enabled: !windowLayouts.busy
                                    onTranslationChanged: {
                                        if (active)
                                            tile.commitRect = {
                                                x: tile.startRect.x,
                                                y: tile.startRect.y,
                                                width: Math.round(Math.max(200, Math.min(10000 - tile.startRect.x, tile.startRect.width + translation.x / canvas.width * 10000))),
                                                height: Math.round(Math.max(200, Math.min(10000 - tile.startRect.y, tile.startRect.height + translation.y / canvas.height * 10000)))
                                            }
                                    }
                                    onActiveChanged: {
                                        if (active) {
                                            win.zone = tile.index
                                            tile.startRect = {x: tile.modelData.x, y: tile.modelData.y, width: tile.modelData.width, height: tile.modelData.height}
                                            tile.commitRect = tile.startRect
                                        } else {
                                            windowLayouts.setZoneRect(tile.index, tile.commitRect.x, tile.commitRect.y, tile.commitRect.width, tile.commitRect.height)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            // Right zone inspector rail.
            Rectangle {
                Layout.preferredWidth: 288
                Layout.fillHeight: true
                color: theme.background

                Rectangle {
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    width: 1
                    color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.09)
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 10
                    enabled: !windowLayouts.busy

                    WfComboBox {
                        Layout.fillWidth: true
                        model: win.zones
                        textRole: "name"
                        currentIndex: win.zone
                        onActivated: win.zone = currentIndex
                    }

                    WfTextField {
                        Layout.fillWidth: true
                        text: win.selectedZone.name
                        placeholderText: qsTr("Zone name")
                        maximumLength: 60
                        onEditingFinished: windowLayouts.setZoneName(win.zone, text)
                    }

                    GridLayout {
                        columns: 2
                        columnSpacing: 10
                        rowSpacing: 8
                        Layout.fillWidth: true

                        Label { text: qsTr("Left (%)"); textFormat: Text.PlainText; font.pixelSize: 12; color: theme.foreground; opacity: 0.78; Layout.fillWidth: true }
                        WfSpinBox { from: 0; to: Math.floor((10000 - win.selectedZone.width) / 100); value: Math.round(win.selectedZone.x / 100); onValueModified: win.changeRect("x", value * 100) }

                        Label { text: qsTr("Top (%)"); textFormat: Text.PlainText; font.pixelSize: 12; color: theme.foreground; opacity: 0.78; Layout.fillWidth: true }
                        WfSpinBox { from: 0; to: Math.floor((10000 - win.selectedZone.height) / 100); value: Math.round(win.selectedZone.y / 100); onValueModified: win.changeRect("y", value * 100) }

                        Label { text: qsTr("Width (%)"); textFormat: Text.PlainText; font.pixelSize: 12; color: theme.foreground; opacity: 0.78; Layout.fillWidth: true }
                        WfSpinBox { from: 2; to: Math.floor((10000 - win.selectedZone.x) / 100); value: Math.round(win.selectedZone.width / 100); onValueModified: win.changeRect("width", value * 100) }

                        Label { text: qsTr("Height (%)"); textFormat: Text.PlainText; font.pixelSize: 12; color: theme.foreground; opacity: 0.78; Layout.fillWidth: true }
                        WfSpinBox { from: 2; to: Math.floor((10000 - win.selectedZone.y) / 100); value: Math.round(win.selectedZone.height / 100); onValueModified: win.changeRect("height", value * 100) }

                        Label { text: qsTr("Gap (pixels)"); textFormat: Text.PlainText; font.pixelSize: 12; color: theme.foreground; opacity: 0.78; Layout.fillWidth: true }
                        WfSpinBox { from: 0; to: 64; value: windowLayouts.layout.gap; onValueModified: windowLayouts.setGap(value) }
                    }

                    WfButton {
                        Layout.fillWidth: true
                        iconName: "clear"
                        danger: true
                        text: qsTr("Remove zone")
                        enabled: !windowLayouts.busy && win.zones.length > 1
                        onClicked: windowLayouts.removeZone(win.zone)
                    }

                    Label {
                        Layout.fillWidth: true
                        text: qsTr("Drag a zone to move it. Drag its corner to resize. Overlapping zones are allowed.")
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        color: theme.foreground
                        opacity: 0.58
                        wrapMode: Text.Wrap
                    }

                    Item { Layout.fillHeight: true }
                }
            }
        }

        WfStatusBar {
            statusText: windowLayouts.busy ? qsTr("Working…") : qsTr("Ready")
            statusTone: windowPicker.currentIndex >= 0 ? "active" : "idle"
            message: windowLayouts.message

            WfButton {
                visible: windowLayouts.busy
                iconName: "stop"
                compact: true
                danger: true
                text: qsTr("Cancel operation")
                onClicked: windowLayouts.cancel()
            }

            WfButton {
                iconName: "undo"
                compact: true
                text: qsTr("Review restore")
                enabled: !windowLayouts.busy && windowLayouts.canRestore
                onClicked: windowLayouts.previewRestore()
            }

            WfButton {
                iconName: "check"
                compact: true
                primary: true
                text: qsTr("Review placement")
                shortcutHint: "Ctrl+Enter"
                enabled: !windowLayouts.busy && windowPicker.currentIndex >= 0 && monitorPicker.currentIndex >= 0
                onClicked: win.reviewPlacement()
            }
        }
    }

    Connections { target: windowLayouts; function onReviewReady() { confirmation.open() } }

    WfDialog {
        id: confirmation
        objectName: "layoutConfirmation"
        title: qsTr("Review window changes")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            text: windowLayouts.review
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rtl
        }
        onAccepted: windowLayouts.apply()
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rtl
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    WfDialog {
        id: discard
        title: qsTr("Discard unsaved layout edits?")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            text: qsTr("Saved layouts and previously placed windows are unchanged.")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rtl
        }
        onAccepted: {
            if (win.discardAction === "load")
                windowLayouts.load(win.pendingFile)
            else {
                win.allowClose = true
                win.close()
            }
        }
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rtl
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rtl
        heading: qsTr("Hermit Crab shortcuts")
        summary: qsTr("Design custom floating window zones as monitor-usable-area percentages, preview placement before floating and positioning a window, and restore the previous session state.")
        shortcuts: [
            { keys: "Ctrl+S", action: qsTr("Save new copy") },
            { keys: "Ctrl+Z", action: qsTr("Undo edit") },
            { keys: "Ctrl+R", action: qsTr("Refresh windows") },
            { keys: "Ctrl+Enter", action: qsTr("Review placement") },
            { keys: "F1 / Ctrl+?", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Ctrl+W / Ctrl+Q", action: qsTr("Close") }
        ]
    }

    Shortcut { sequence: "Ctrl+S"; enabled: !windowLayouts.busy; onActivated: windowLayouts.save() }
    Shortcut { sequence: "Ctrl+Z"; enabled: !windowLayouts.busy && !(win.activeFocusItem instanceof TextInput) && !(win.activeFocusItem instanceof TextEdit); onActivated: windowLayouts.undoEdit() }
    Shortcut { sequence: "Ctrl+R"; enabled: !windowLayouts.busy; onActivated: windowLayouts.refresh() }
    Shortcut { sequence: "Ctrl+Return"; enabled: !windowLayouts.busy; onActivated: win.reviewPlacement() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.opened ? help.close() : help.open() }
    Component.onCompleted: windowLayouts.refresh()
}
