import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win; width: 800; height: 620; minimumWidth: 620; minimumHeight: 440
    visible: true; title: qsTr("Swift — Window Switcher"); color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent; Material.foreground: theme.foreground; Material.background: theme.background; Material.roundedScale: theme.radius
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.enabled: rtl; LayoutMirroring.childrenInherit: true
    onClosing: function(event) { if (windowSwitcher.busy) { windowSwitcher.cancel(); event.accepted = false } }
    component PlainLabel: Label { color: theme.foreground; textFormat: Text.PlainText; wrapMode: Text.WordWrap }
    component ActionButton: Button { id: action; contentItem: Label { text: action.text; textFormat: Text.PlainText; color: theme.foreground; opacity: action.enabled ? 1 : 0.4; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter } }
    function step(delta) { if (windows.count) windows.currentIndex = (windows.currentIndex + delta + windows.count) % windows.count }
    function activate() { if (windows.currentIndex >= 0 && !windowSwitcher.busy) windowSwitcher.focus(windowSwitcher.windows[windows.currentIndex].address) }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 24; spacing: 12
        RowLayout {
            PlainLabel { Layout.fillWidth: true; text: win.title; font.bold: true; font.pixelSize: 24 }
            ActionButton { text: qsTr("Refresh"); enabled: !windowSwitcher.busy; onClicked: windowSwitcher.refresh() }
            ActionButton { text: qsTr("Help"); onClicked: help.open() }
        }
        PlainLabel { Layout.fillWidth: true; text: qsTr("Choose an application and focus one of its windows. Windows stay in their existing workspaces.") }
        RowLayout {
            ComboBox { id: apps; objectName: "switcherApps"; Layout.fillWidth: true; model: windowSwitcher.applications; currentIndex: windowSwitcher.applications.indexOf(windowSwitcher.application); enabled: !windowSwitcher.busy; onActivated: windowSwitcher.setApplication(currentText) }
            ComboBox { Layout.preferredWidth: 240; model: [qsTr("All workspaces"), qsTr("Starting workspace"), qsTr("Starting monitor")]; enabled: !windowSwitcher.busy; onActivated: windowSwitcher.setScope(currentIndex) }
        }
        ListView {
            id: windows; objectName: "switcherWindows"; Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 6
            model: windowSwitcher.windows; currentIndex: count ? 0 : -1
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                required property var modelData; required property int index
                width: windows.width; height: 82; highlighted: windows.currentIndex === index; enabled: !windowSwitcher.busy
                contentItem: ColumnLayout {
                    PlainLabel { Layout.fillWidth: true; text: modelData.title || modelData.initialClass; maximumLineCount: 1; elide: Text.ElideRight; font.bold: true }
                    PlainLabel { Layout.fillWidth: true; text: qsTr("Workspace %1 · Monitor %2 · %3").arg(modelData.workspace.name).arg(modelData.monitor).arg(modelData.address); maximumLineCount: 1; elide: Text.ElideRight }
                }
                onClicked: { windows.currentIndex = index; win.activate() }
            }
            PlainLabel { anchors.centerIn: parent; width: parent.width; horizontalAlignment: Text.AlignHCenter; visible: windows.count === 0 && !windowSwitcher.busy; text: qsTr("No matching windows. Try another application or scope.") }
        }
        PlainLabel { Layout.fillWidth: true; visible: text.length > 0; text: windowSwitcher.message }
        RowLayout {
            BusyIndicator { visible: running; running: windowSwitcher.busy; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
            ActionButton { text: qsTr("Cancel operation"); visible: windowSwitcher.busy; onClicked: windowSwitcher.cancel() }
            Item { Layout.fillWidth: true }
            ActionButton { text: qsTr("Previous"); enabled: !windowSwitcher.busy && windows.count > 1; onClicked: win.step(-1) }
            ActionButton { text: qsTr("Next"); enabled: !windowSwitcher.busy && windows.count > 1; onClicked: win.step(1) }
            ActionButton { text: qsTr("Focus window"); enabled: !windowSwitcher.busy && windows.currentIndex >= 0; onClicked: win.activate() }
        }
    }
    Dialog {
        id: help; anchors.centerIn: Overlay.overlay; width: Math.min(680, win.width - 48); title: qsTr("Swift shortcuts"); modal: true; focus: true; standardButtons: Dialog.Close
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
        contentItem: PlainLabel { LayoutMirroring.enabled: win.rtl; text: qsTr("Ctrl+N / Ctrl+P: select next / previous window\nEnter: focus selected window\nCtrl+R: refresh\nEscape / Ctrl+W: close\nF1: help\n\nApplications match their exact initial window class. Workspace and monitor filters use the window active when Swift opened. Grouped, hidden and special-workspace windows are excluded. Focusing may switch workspaces; it never moves windows. No global keybinding is installed.") }
        footer: DialogButtonBox { standardButtons: Dialog.Close; onRejected: help.reject(); LayoutMirroring.enabled: win.rtl; LayoutMirroring.childrenInherit: true }
    }
    Connections { target: windowSwitcher; function onFocused() { win.close() } }
    Shortcut { sequence: "Ctrl+N"; onActivated: win.step(1) }
    Shortcut { sequence: "Ctrl+P"; onActivated: win.step(-1) }
    Shortcut { sequence: "Return"; enabled: !help.visible; onActivated: win.activate() }
    Shortcut { sequence: "Ctrl+R"; onActivated: windowSwitcher.refresh() }
    Shortcut { sequence: "Escape"; enabled: !help.visible; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Component.onCompleted: windowSwitcher.refresh()
}
