import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1180; height: 880; minimumWidth: 960; minimumHeight: 740
    visible: true; title: qsTr("Hermit Crab — Window Layouts"); color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground; Material.roundedScale: theme.radius
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.enabled: rtl; LayoutMirroring.childrenInherit: true
    property int zone: 0
    property bool allowClose: false
    property string pendingFile: ""
    property string discardAction: ""
    readonly property var zones: windowLayouts.layout.zones || []
    readonly property var selectedZone: zone >= 0 && zone < zones.length ? zones[zone] : ({name: "", x: 0, y: 0, width: 10000, height: 10000})
    onZonesChanged: if (zone >= zones.length) zone = Math.max(0, zones.length - 1)
    onClosing: function(event) { if (windowLayouts.busy) event.accepted = false; else if (windowLayouts.dirty && !allowClose) { event.accepted = false; discardAction = "close"; discard.open() } }
    component PlainLabel: Label { color: theme.foreground; textFormat: Text.PlainText; wrapMode: Text.WordWrap }
    component ActionButton: Button { id: action; contentItem: Label { text: action.text; textFormat: Text.PlainText; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; color: theme.foreground; opacity: action.enabled ? 1 : 0.4 } }
    component PanelDialog: Dialog {
        id: panel; anchors.centerIn: Overlay.overlay; width: Math.min(780, win.width - 48); modal: true; focus: true
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
        footer: DialogButtonBox { standardButtons: panel.standardButtons; onAccepted: panel.accept(); onRejected: panel.reject(); LayoutMirroring.enabled: win.rtl; LayoutMirroring.childrenInherit: true }
    }
    function changeRect(field, value) { const z = win.selectedZone; windowLayouts.setZoneRect(win.zone, field === "x" ? value : z.x, field === "y" ? value : z.y, field === "width" ? value : z.width, field === "height" ? value : z.height) }
    function reviewPlacement() { if (windowPicker.currentIndex >= 0 && monitorPicker.currentIndex >= 0) windowLayouts.preview(windowPicker.currentValue, monitorPicker.currentValue, win.zone) }
    ScrollView {
        id: body; anchors { left: parent.left; right: parent.right; top: parent.top; bottom: footer.top; margins: 24 }
        clip: true; contentWidth: availableWidth; contentHeight: editor.height
    ColumnLayout {
        id: editor
        width: body.availableWidth; spacing: 10
        RowLayout {
            PlainLabel { Layout.fillWidth: true; text: win.title; font.bold: true; font.pixelSize: 24 }
            ActionButton { text: qsTr("Refresh windows"); enabled: !windowLayouts.busy; onClicked: windowLayouts.refresh() }
            ActionButton { text: qsTr("Help"); onClicked: help.open() }
        }
        PlainLabel { Layout.fillWidth: true; text: qsTr("Design zones, select a window, and review its placement. Applying a zone makes that window floating.") }
        RowLayout {
            ComboBox { id: profiles; Layout.fillWidth: true; model: windowLayouts.profiles; textRole: "name"; valueRole: "file"; enabled: !windowLayouts.busy }
            ActionButton { text: qsTr("Load layout"); enabled: !windowLayouts.busy && profiles.currentIndex >= 0; onClicked: { win.pendingFile = profiles.currentValue; if (windowLayouts.dirty) { win.discardAction = "load"; discard.open() } else windowLayouts.load(win.pendingFile) } }
            TextField { Layout.fillWidth: true; text: windowLayouts.layout.name; placeholderText: qsTr("Layout name"); maximumLength: 80; enabled: !windowLayouts.busy; onEditingFinished: windowLayouts.setName(text) }
            ActionButton { text: qsTr("Save new copy"); enabled: !windowLayouts.busy; onClicked: windowLayouts.save() }
        }
        RowLayout {
            ComboBox { id: windowPicker; Layout.fillWidth: true; model: windowLayouts.windows; textRole: "label"; valueRole: "address"; enabled: !windowLayouts.busy }
            ComboBox { id: monitorPicker; Layout.preferredWidth: 260; model: windowLayouts.monitors; textRole: "name"; valueRole: "name"; enabled: !windowLayouts.busy }
        }
        RowLayout {
            ActionButton { text: qsTr("Two columns"); enabled: !windowLayouts.busy; onClicked: windowLayouts.preset(2, 1) }
            ActionButton { text: qsTr("Three columns"); enabled: !windowLayouts.busy; onClicked: windowLayouts.preset(3, 1) }
            ActionButton { text: qsTr("Four-zone grid"); enabled: !windowLayouts.busy; onClicked: windowLayouts.preset(2, 2) }
            ActionButton { text: qsTr("Add zone"); enabled: !windowLayouts.busy && win.zones.length < 20; onClicked: { windowLayouts.addZone(); win.zone = win.zones.length - 1 } }
            Item { Layout.fillWidth: true }
            ActionButton { text: qsTr("Undo edit"); enabled: !windowLayouts.busy && windowLayouts.canUndoEdit; onClicked: windowLayouts.undoEdit() }
        }
        RowLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 20
            ColumnLayout {
                Layout.fillWidth: true; Layout.fillHeight: true
                PlainLabel { Layout.fillWidth: true; text: qsTr("Drag a zone to move it. Drag its corner to resize. Overlapping zones are allowed.") }
                Item {
                    id: previewSpace; Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 240
                    readonly property var area: monitorPicker.currentIndex >= 0 ? windowLayouts.monitors[monitorPicker.currentIndex].area : ({width: 1600, height: 900})
                    Rectangle {
                        id: canvas; objectName: "zoneCanvas"; anchors.centerIn: parent
                        width: Math.min(parent.width, parent.height * previewSpace.area.width / previewSpace.area.height)
                        height: width * previewSpace.area.height / previewSpace.area.width
                        color: theme.background; border.color: theme.foreground; clip: true
                        LayoutMirroring.enabled: false; LayoutMirroring.childrenInherit: true
                        Repeater {
                            model: win.zones
                            delegate: Rectangle {
                                id: tile; required property var modelData; required property int index
                                objectName: "layoutZone" + index
                                property var startRect: ({x: 0, y: 0, width: 0, height: 0})
                                property var commitRect: ({x: 0, y: 0, width: 0, height: 0})
                                readonly property real nx: moveDrag.active ? Math.max(0, Math.min(10000 - modelData.width, startRect.x + moveDrag.translation.x / canvas.width * 10000)) : modelData.x
                                readonly property real ny: moveDrag.active ? Math.max(0, Math.min(10000 - modelData.height, startRect.y + moveDrag.translation.y / canvas.height * 10000)) : modelData.y
                                readonly property real nw: resizeDrag.active ? Math.max(200, Math.min(10000 - modelData.x, startRect.width + resizeDrag.translation.x / canvas.width * 10000)) : modelData.width
                                readonly property real nh: resizeDrag.active ? Math.max(200, Math.min(10000 - modelData.y, startRect.height + resizeDrag.translation.y / canvas.height * 10000)) : modelData.height
                                x: nx / 10000 * canvas.width; y: ny / 10000 * canvas.height
                                width: nw / 10000 * canvas.width; height: nh / 10000 * canvas.height
                                color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, win.zone === index ? 0.30 : 0.10)
                                border.color: theme.accent; border.width: win.zone === index ? 3 : 1
                                PlainLabel { anchors.centerIn: parent; width: Math.max(0, parent.width - 16); horizontalAlignment: Text.AlignHCenter; maximumLineCount: 2; elide: Text.ElideRight; text: tile.modelData.name }
                                TapHandler { onTapped: win.zone = tile.index }
                                DragHandler {
                                    id: moveDrag; objectName: "zoneMoveDrag"; target: null; enabled: !windowLayouts.busy
                                    onTranslationChanged: if (active) tile.commitRect = {x: Math.round(Math.max(0, Math.min(10000 - tile.startRect.width, tile.startRect.x + translation.x / canvas.width * 10000))), y: Math.round(Math.max(0, Math.min(10000 - tile.startRect.height, tile.startRect.y + translation.y / canvas.height * 10000))), width: tile.startRect.width, height: tile.startRect.height}
                                    onActiveChanged: {
                                        if (active) { win.zone = tile.index; tile.startRect = {x: tile.modelData.x, y: tile.modelData.y, width: tile.modelData.width, height: tile.modelData.height}; tile.commitRect = tile.startRect }
                                        else windowLayouts.setZoneRect(tile.index, tile.commitRect.x, tile.commitRect.y, tile.commitRect.width, tile.commitRect.height)
                                    }
                                }
                                Rectangle {
                                    width: 18; height: 18; anchors.right: parent.right; anchors.bottom: parent.bottom; color: theme.accent
                                    DragHandler {
                                        id: resizeDrag; objectName: "zoneResizeDrag"; target: null; enabled: !windowLayouts.busy
                                        onTranslationChanged: if (active) tile.commitRect = {x: tile.startRect.x, y: tile.startRect.y, width: Math.round(Math.max(200, Math.min(10000 - tile.startRect.x, tile.startRect.width + translation.x / canvas.width * 10000))), height: Math.round(Math.max(200, Math.min(10000 - tile.startRect.y, tile.startRect.height + translation.y / canvas.height * 10000)))}
                                        onActiveChanged: {
                                            if (active) { win.zone = tile.index; tile.startRect = {x: tile.modelData.x, y: tile.modelData.y, width: tile.modelData.width, height: tile.modelData.height}; tile.commitRect = tile.startRect }
                                            else windowLayouts.setZoneRect(tile.index, tile.commitRect.x, tile.commitRect.y, tile.commitRect.width, tile.commitRect.height)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
                PlainLabel { Layout.fillWidth: true; text: qsTr("Preview uses the monitor's usable area after scaling, rotation and reserved panels. The configured gap is applied when placing a window.") }
            }
            ColumnLayout {
                Layout.preferredWidth: 280; Layout.alignment: Qt.AlignTop
                ComboBox { Layout.fillWidth: true; model: win.zones; textRole: "name"; currentIndex: win.zone; onActivated: win.zone = currentIndex; enabled: !windowLayouts.busy }
                TextField { Layout.fillWidth: true; text: win.selectedZone.name; placeholderText: qsTr("Zone name"); maximumLength: 60; enabled: !windowLayouts.busy; onEditingFinished: windowLayouts.setZoneName(win.zone, text) }
                GridLayout {
                    columns: 2; Layout.fillWidth: true; enabled: !windowLayouts.busy
                    PlainLabel { text: qsTr("Left (%)") }
                    SpinBox { from: 0; to: Math.floor((10000 - win.selectedZone.width) / 100); value: Math.round(win.selectedZone.x / 100); editable: true; onValueModified: win.changeRect("x", value * 100) }
                    PlainLabel { text: qsTr("Top (%)") }
                    SpinBox { from: 0; to: Math.floor((10000 - win.selectedZone.height) / 100); value: Math.round(win.selectedZone.y / 100); editable: true; onValueModified: win.changeRect("y", value * 100) }
                    PlainLabel { text: qsTr("Width (%)") }
                    SpinBox { from: 2; to: Math.floor((10000 - win.selectedZone.x) / 100); value: Math.round(win.selectedZone.width / 100); editable: true; onValueModified: win.changeRect("width", value * 100) }
                    PlainLabel { text: qsTr("Height (%)") }
                    SpinBox { from: 2; to: Math.floor((10000 - win.selectedZone.y) / 100); value: Math.round(win.selectedZone.height / 100); editable: true; onValueModified: win.changeRect("height", value * 100) }
                    PlainLabel { text: qsTr("Gap (pixels)") }
                    SpinBox { from: 0; to: 64; value: windowLayouts.layout.gap; editable: true; onValueModified: windowLayouts.setGap(value) }
                }
                ActionButton { text: qsTr("Remove zone"); enabled: !windowLayouts.busy && win.zones.length > 1; onClicked: windowLayouts.removeZone(win.zone) }
            }
        }
    }
    }
    ColumnLayout {
        id: footer; anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 24 }
        ScrollView { Layout.fillWidth: true; Layout.preferredHeight: Math.min(status.implicitHeight + 8, 70); visible: status.text.length > 0; clip: true; contentWidth: availableWidth
            TextArea { id: status; text: windowLayouts.message; readOnly: true; textFormat: TextEdit.PlainText; wrapMode: TextEdit.Wrap; color: theme.foreground; background: null }
        }
        RowLayout {
            Layout.fillWidth: true
            BusyIndicator { running: windowLayouts.busy; visible: running; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
            ActionButton { text: qsTr("Cancel operation"); visible: windowLayouts.busy; onClicked: windowLayouts.cancel() }
            Item { Layout.fillWidth: true }
            ActionButton { text: qsTr("Review restore"); enabled: !windowLayouts.busy && windowLayouts.canRestore; onClicked: windowLayouts.previewRestore() }
            ActionButton { text: qsTr("Review placement"); enabled: !windowLayouts.busy && windowPicker.currentIndex >= 0 && monitorPicker.currentIndex >= 0; onClicked: win.reviewPlacement() }
        }
    }
    Connections { target: windowLayouts; function onReviewReady() { confirmation.open() } }
    PanelDialog { id: confirmation; objectName: "layoutConfirmation"; title: qsTr("Review window changes"); standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: PlainLabel { text: windowLayouts.review; LayoutMirroring.enabled: win.rtl }
        onAccepted: windowLayouts.apply()
    }
    PanelDialog { id: discard; title: qsTr("Discard unsaved layout edits?"); standardButtons: Dialog.Ok | Dialog.Cancel; contentItem: PlainLabel { text: qsTr("Saved layouts and previously placed windows are unchanged.") } onAccepted: { if (win.discardAction === "load") windowLayouts.load(win.pendingFile); else { win.allowClose = true; win.close() } } }
    PanelDialog { id: help; title: qsTr("Hermit Crab shortcuts"); standardButtons: Dialog.Close; contentItem: PlainLabel { text: qsTr("Ctrl+S: save a new layout copy\nCtrl+Z: undo a layout edit\nCtrl+R: refresh windows and monitors\nCtrl+Return: review placement\nCtrl+W / Ctrl+Q: close\nF1 / Ctrl+?: help\n\nDrag zones and resize their bottom-right corners, or use percentage fields. Coordinates stay physically left-to-right in every language. Select an actual window and monitor before review. Placement makes the window floating. Restore saves one previous window state for this compositor session; restoring a tiled window follows the current tiling layout. Fullscreen, pinned and grouped windows are excluded. No automatic snapping or keybindings are installed."); LayoutMirroring.enabled: win.rtl } }
    Shortcut { sequence: "Ctrl+S"; enabled: !windowLayouts.busy; onActivated: windowLayouts.save() }
    Shortcut { sequence: "Ctrl+Z"; enabled: !windowLayouts.busy && !(win.activeFocusItem instanceof TextInput) && !(win.activeFocusItem instanceof TextEdit); onActivated: windowLayouts.undoEdit() }
    Shortcut { sequence: "Ctrl+R"; enabled: !windowLayouts.busy; onActivated: windowLayouts.refresh() }
    Shortcut { sequence: "Ctrl+Return"; enabled: !windowLayouts.busy; onActivated: win.reviewPlacement() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.open() }
    Component.onCompleted: windowLayouts.refresh()
}
