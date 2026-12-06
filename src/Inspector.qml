import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1060; height: 760
    minimumWidth: 760; minimumHeight: 620
    visible: true
    title: qsTr("Mablung — File Inspector")
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property url target: initialInspectTarget
    readonly property var selected: processes.currentIndex >= 0 && processes.currentIndex < inspector.rows.length ? inspector.rows[processes.currentIndex] : null
    function select(urls) { if (urls.length) { target = urls[0]; inspector.inspect(target) } }
    function describe(uses) {
        return uses.map(function(use) {
            var kind = use.kind === "fd" ? qsTr("Open handle %1").arg(use.handle)
                : use.kind === "cwd" ? qsTr("Working directory")
                : use.kind === "exe" ? qsTr("Executable") : qsTr("Memory mapping")
            return kind + "\n" + use.path
        }).join("\n\n")
    }
    Component.onCompleted: if (target.toString()) inspector.inspect(target)
    onClosing: function(close) { if (inspector.busy) { close.accepted = false; inspector.cancel() } }
    Connections { target: inspectorPicker; function onSelected(urls) { win.select(urls) } }
    Shortcut { sequence: "Ctrl+O"; enabled: !inspector.busy; onActivated: inspectorPicker.openFile() }
    Shortcut { sequence: "F5"; enabled: !inspector.busy && win.target.toString().length > 0; onActivated: inspector.inspect(win.target) }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Escape"; enabled: !help.opened; onActivated: { if (inspector.busy) inspector.cancel(); else win.close() } }
    DropArea { anchors.fill: parent; enabled: !inspector.busy; onDropped: function(drop) { if (drop.hasUrls) win.select(drop.urls) } }
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 24; spacing: 12
            Label { text: qsTr("Mablung — File Inspector"); font.pixelSize: 24; font.bold: true; Layout.fillWidth: true; wrapMode: Text.Wrap }
            Label { text: qsTr("See which processes are using a file or folder. Inspection never stops a process."); Layout.fillWidth: true; wrapMode: Text.Wrap }
            RowLayout {
                spacing: 12
                Button { text: qsTr("Select file…"); enabled: !inspector.busy; onClicked: inspectorPicker.openFile(); Material.roundedScale: theme.radius }
                Button { text: qsTr("Select folder…"); enabled: !inspector.busy; onClicked: inspectorPicker.openDirectory(); Material.roundedScale: theme.radius }
                Button { objectName: "inspectorRefresh"; text: qsTr("Refresh"); enabled: !inspector.busy && win.target.toString().length > 0; onClicked: inspector.inspect(win.target); Material.roundedScale: theme.radius }
                Button { text: qsTr("Cancel"); visible: inspector.busy; onClicked: inspector.cancel(); Material.roundedScale: theme.radius }
                BusyIndicator { running: inspector.busy; visible: running; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
                Item { Layout.fillWidth: true }
                Button { text: qsTr("Help"); onClicked: help.open(); Material.roundedScale: theme.radius }
            }
            Label { text: win.target.toString() || qsTr("Choose a file or folder, or drop one here."); textFormat: Text.PlainText; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; opacity: 0.8 }
            Label {
                visible: inspector.summary.timestamp !== undefined
                text: qsTr("Snapshot: %1 · Processes inspected: %2 · Matching: %3").arg(inspector.summary.timestamp || "").arg(inspector.summary.scanned || 0).arg(inspector.rows.length)
                Layout.fillWidth: true; wrapMode: Text.Wrap
            }
            Label {
                visible: inspector.summary.timestamp !== undefined
                text: qsTr("Unavailable or incomplete: %1 · Changed or exited: %2").arg(inspector.summary.unavailable || 0).arg(inspector.summary.changed || 0)
                Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.8
            }
            Label { visible: !!inspector.summary.cancelled || !!inspector.summary.limited; text: inspector.summary.cancelled ? qsTr("Scan cancelled. These results are partial.") : qsTr("Scan limits reached. These results are partial."); Layout.fillWidth: true; wrapMode: Text.Wrap }
            RowLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; spacing: 16
                Rectangle {
                    Layout.preferredWidth: 280; Layout.fillHeight: true
                    color: theme.colors.lighter_background || theme.background
                    border.color: theme.colors.selection; radius: theme.radius
                    ListView {
                        id: processes; objectName: "inspectorProcesses"
                        anchors.fill: parent; anchors.margins: 8; clip: true; spacing: 4
                        model: inspector.rows; currentIndex: count ? 0 : -1
                        ScrollBar.vertical: ScrollBar {}
                        delegate: ItemDelegate {
                            required property var modelData
                            required property int index
                            width: ListView.view.width - 12
                            highlighted: ListView.isCurrentItem
                            contentItem: Label { text: modelData.name + "\n" + qsTr("PID %1 · %2").arg(modelData.pid).arg(modelData.owner); textFormat: Text.PlainText; wrapMode: Text.WrapAnywhere }
                            onClicked: processes.currentIndex = index
                        }
                    }
                    Label { anchors.centerIn: parent; width: parent.width - 32; visible: processes.count === 0; text: inspector.busy ? qsTr("Inspecting processes…") : inspector.summary.timestamp === undefined ? qsTr("Choose a file or folder, or drop one here.") : qsTr("No matching processes in this snapshot."); wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter }
                }
                ColumnLayout {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    Label { text: win.selected ? qsTr("%1 — PID %2").arg(win.selected.name).arg(win.selected.pid) : qsTr("Select a process to inspect its file references."); textFormat: Text.PlainText; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere; font.bold: true }
                    Label { visible: !!win.selected; text: win.selected ? qsTr("Owner: %1 (UID %2)").arg(win.selected.owner).arg(win.selected.uid) : ""; textFormat: Text.PlainText; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere }
                    Label { visible: !!win.selected && !!win.selected.partial; text: qsTr("Some information for this process was unavailable."); Layout.fillWidth: true; wrapMode: Text.Wrap }
                    ScrollView {
                        Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                        TextArea { objectName: "inspectorDetails"; text: win.selected ? win.describe(win.selected.uses) : ""; readOnly: true; selectByMouse: true; textFormat: TextEdit.PlainText; wrapMode: TextEdit.WrapAnywhere; Accessible.name: qsTr("File references") }
                    }
                }
            }
            Label { visible: inspector.message.length > 0; text: inspector.message; textFormat: Text.PlainText; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere }
            Label { text: qsTr("Results can change immediately. Open references do not necessarily mean a file is locked. F5: refresh · F1: help"); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.7 }
        }
    }
    Dialog {
        id: help; objectName: "inspectorHelp"
        anchors.centerIn: Overlay.overlay; width: Math.min(win.width - 48, 640)
        modal: true; focus: true; title: qsTr("About file inspection")
        standardButtons: Dialog.Close
        background: Rectangle { color: theme.background; border.color: theme.colors.selection; radius: theme.radius }
        contentItem: Label {
            wrapMode: Text.Wrap; textFormat: Text.PlainText; LayoutMirroring.enabled: win.rightToLeft
            text: qsTr("Select one file or folder. Files are matched by filesystem identity, including hard links. Folder results include references under its path in the same mount namespace.\n\nChecks open handles, working directories, executables, and memory mappings. A reference is not proof of a lock, and an empty result is not proof that a path is unused.\n\nPermissions, hidden processes, containers, and processes changing during the scan can limit results. No elevated access is requested. Refresh to take another snapshot.\n\nLimits: 100,000 processes, 200,000 handles overall, 4,096 handles per process, 2,000 matching processes, and 64 references per process. Memory-map reads are capped at 4 MiB per process.\n\nCtrl+O: select file · F5: refresh · Escape: cancel or close")
        }
    }
}
