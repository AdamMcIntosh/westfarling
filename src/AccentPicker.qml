import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
ApplicationWindow {
    id: win; width: 860; height: 660; minimumWidth: 640; minimumHeight: 460
    visible: true; title: qsTr("Lark — Accent Picker"); color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground; Material.roundedScale: theme.radius
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.enabled: rtl; LayoutMirroring.childrenInherit: true
    property string selection: ""
    readonly property var rows: accentPicker.results
    readonly property int selectedIndex: { for (let i = 0; i < rows.length; ++i) if (rows[i].character === selection) return i; return rows.length ? 0 : -1 }
    readonly property var selected: selectedIndex >= 0 ? rows[selectedIndex] : ({})
    onClosing: function(event) { if (accentPicker.busy) { event.accepted = false; accentPicker.cancel() } }
    component PlainLabel: Label { textFormat: Text.PlainText; wrapMode: Text.WordWrap; color: theme.foreground }
    component ActionButton: Button { id: action; Material.roundedScale: theme.radius; contentItem: Label { text: action.text; textFormat: Text.PlainText; color: theme.foreground; opacity: action.enabled ? 1 : 0.4; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter } }
    function step(delta) { if (rows.length) { const index = (selectedIndex + delta + rows.length) % rows.length; selection = rows[index].character; list.positionViewAtIndex(index, ListView.Contain) } }
    function copySelected() { if (selectedIndex >= 0) accentPicker.copy(selected.character) }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 24; spacing: 12
        RowLayout {
            PlainLabel { Layout.fillWidth: true; text: win.title; font.bold: true; font.pixelSize: 24 }
            ActionButton { text: qsTr("Reload saved lists"); enabled: !accentPicker.busy; onClicked: accentPicker.reload() }
            ActionButton { text: qsTr("Help"); onClicked: help.open() }
        }
        PlainLabel { Layout.fillWidth: true; text: qsTr("Find a Latin accent or ligature, copy it, then paste it into your application.") }
        PlainLabel { Layout.fillWidth: true; text: qsTr("Search a letter, accent, character or U+ code") }
        RowLayout {
            TextField { id: search; objectName: "accentSearch"; Layout.fillWidth: true; Accessible.name: qsTr("Search a letter, accent, character or U+ code"); maximumLength: 100; selectByMouse: true; onTextEdited: { win.selection = ""; accentPicker.search(text) } }
            ComboBox { id: view; Layout.preferredWidth: 190; leftPadding: 0; rightPadding: 0
                model: [qsTr("All characters"), qsTr("Favorites"), qsTr("Recent")]
                contentItem: PlainLabel { text: view.displayText; leftPadding: win.rtl ? 36 : 12; rightPadding: win.rtl ? 12 : 36; verticalAlignment: Text.AlignVCenter; maximumLineCount: 1; elide: Text.ElideRight }
                onActivated: { win.selection = ""; accentPicker.setView(currentIndex) }
            }
        }
        ListView {
            id: list; objectName: "accentResults"; Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 4; currentIndex: win.selectedIndex
            model: win.rows; ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                required property var modelData; required property int index
                width: list.width; height: 86; highlighted: index === win.selectedIndex
                onClicked: win.selection = modelData.character
                onDoubleClicked: accentPicker.copy(modelData.character)
                contentItem: RowLayout {
                    PlainLabel { Layout.preferredWidth: 60; text: modelData.character; font.pixelSize: 36; horizontalAlignment: Text.AlignHCenter }
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 4
                        PlainLabel { Layout.fillWidth: true; text: modelData.name + " · " + modelData.codepoint; maximumLineCount: 1; elide: Text.ElideRight }
                        PlainLabel { Layout.fillWidth: true; text: modelData.compose ? qsTr("Compose → %1").arg(modelData.compose) : qsTr("No Compose hint in the reference table"); maximumLineCount: 1; elide: Text.ElideRight }
                    }
                    ActionButton { text: modelData.favorite ? "★" : "☆"; Accessible.name: modelData.favorite ? qsTr("Remove favorite") : qsTr("Add favorite"); enabled: !accentPicker.busy; onClicked: { win.selection = modelData.character; accentPicker.toggleFavorite(modelData.character) } }
                }
            }
            PlainLabel { anchors.centerIn: parent; width: parent.width; horizontalAlignment: Text.AlignHCenter; visible: !win.rows.length; text: qsTr("No matching characters. Try a letter such as e, an accent such as acute, or another list.") }
        }
        PlainLabel { Layout.fillWidth: true; text: accentPicker.message; visible: text.length > 0 }
        RowLayout {
            BusyIndicator { running: accentPicker.busy; visible: running; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
            ActionButton { text: qsTr("Cancel copy"); visible: accentPicker.busy; onClicked: accentPicker.cancel() }
            ActionButton { text: qsTr("Clear recent"); visible: view.currentIndex === 2; enabled: !accentPicker.busy; onClicked: clearRecent.open() }
            Item { Layout.fillWidth: true }
            PlainLabel { text: win.selected.character || ""; font.pixelSize: 28 }
            ActionButton { text: qsTr("Copy character"); enabled: !accentPicker.busy && win.selectedIndex >= 0; onClicked: win.copySelected() }
        }
    }
    component PanelDialog: Dialog {
        id: panel; anchors.centerIn: Overlay.overlay; width: Math.min(740, win.width - 48); modal: true; focus: true
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
        footer: DialogButtonBox { standardButtons: panel.standardButtons; onAccepted: panel.accept(); onRejected: panel.reject(); LayoutMirroring.enabled: win.rtl; LayoutMirroring.childrenInherit: true }
    }
    PanelDialog { id: clearRecent; title: qsTr("Clear recent characters?"); standardButtons: Dialog.Ok | Dialog.Cancel; contentItem: PlainLabel { text: qsTr("Favorites and clipboard contents are kept."); LayoutMirroring.enabled: win.rtl } onAccepted: accentPicker.clearRecent() }
    PanelDialog { id: help; title: qsTr("Lark shortcuts and Compose"); standardButtons: Dialog.Close; contentItem: PlainLabel { LayoutMirroring.enabled: win.rtl; text: qsTr("Up / Down: select a character\nEnter: copy selected character\nCtrl+D: toggle favorite\nCtrl+F: focus search\nCtrl+W / Escape: close\nF1: help\n\nOmarchy's default Shift+Caps Lock starts Compose when that option is enabled. Release the keys, then type the sequence shown. For example: Compose, apostrophe, e gives é. Your app, locale or custom Compose table may differ. Wren's Caps Lock presets can replace the default Compose option.\n\nCopy replaces the clipboard only when requested. Lark does not type into another window or install a global keybinding. Recent characters are saved only after a successful copy; favorites are stored separately.") } }
    Shortcut { sequence: "Down"; enabled: !help.visible && !clearRecent.visible && !view.popup.visible; onActivated: win.step(1) }
    Shortcut { sequence: "Up"; enabled: !help.visible && !clearRecent.visible && !view.popup.visible; onActivated: win.step(-1) }
    Shortcut { sequence: "Return"; enabled: !help.visible && !clearRecent.visible && !view.popup.visible; onActivated: win.copySelected() }
    Shortcut { sequence: "Ctrl+D"; enabled: win.selectedIndex >= 0 && !accentPicker.busy && !help.visible; onActivated: accentPicker.toggleFavorite(win.selected.character) }
    Shortcut { sequence: "Ctrl+F"; onActivated: search.forceActiveFocus() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Escape"; enabled: !help.visible && !clearRecent.visible && !view.popup.visible; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Component.onCompleted: search.forceActiveFocus()
}
