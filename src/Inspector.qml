import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1060
    height: 740
    minimumWidth: 760
    minimumHeight: 580
    visible: true
    title: qsTr("Falcon — File Inspector")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property url target: initialInspectTarget
    readonly property var selected: processes.currentIndex >= 0 && processes.currentIndex < inspector.rows.length
        ? inspector.rows[processes.currentIndex]
        : null

    function select(urls) {
        if (urls.length) {
            target = urls[0]
            inspector.inspect(target)
        }
    }
    function describe(uses) {
        return uses.map(function(use) {
            var kind = use.kind === "fd" ? qsTr("Open handle %1").arg(use.handle)
                : use.kind === "cwd" ? qsTr("Working directory")
                : use.kind === "exe" ? qsTr("Executable") : qsTr("Memory mapping")
            return kind + "\n" + use.path
        }).join("\n\n")
    }

    Component.onCompleted: {
        if (target.toString())
            inspector.inspect(target)
    }
    onClosing: function(close) {
        if (inspector.busy) {
            close.accepted = false
            inspector.cancel()
        }
    }

    Connections { target: inspectorPicker; function onSelected(urls) { win.select(urls) } }

    Shortcut { sequence: "Ctrl+O"; enabled: !inspector.busy && !help.opened; onActivated: inspectorPicker.openFile() }
    Shortcut { sequence: "F5"; enabled: !inspector.busy && win.target.toString().length > 0 && !help.opened; onActivated: inspector.inspect(win.target) }
    Shortcut { sequence: "?"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Escape"; enabled: !help.opened; onActivated: { if (inspector.busy) inspector.cancel(); else win.close() } }

    DropArea {
        anchors.fill: parent
        enabled: !inspector.busy
        onDropped: function(drop) {
            if (drop.hasUrls)
                win.select(drop.urls)
        }
    }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            WfTopBar {
                iconName: "shield"
                title: qsTr("Falcon")

                WfButton {
                    iconName: "file"
                    text: qsTr("Select file…")
                    shortcutHint: "Ctrl+O"
                    primary: win.target.toString().length === 0
                    enabled: !inspector.busy
                    onClicked: inspectorPicker.openFile()
                }

                WfButton {
                    iconName: "folder"
                    text: qsTr("Select folder…")
                    enabled: !inspector.busy
                    onClicked: inspectorPicker.openDirectory()
                }

                WfButton {
                    objectName: "inspectorRefresh"
                    iconName: "refresh"
                    text: qsTr("Refresh")
                    shortcutHint: "F5"
                    enabled: !inspector.busy && win.target.toString().length > 0
                    onClicked: inspector.inspect(win.target)
                }

                WfButton {
                    visible: inspector.busy
                    iconName: "stop"
                    danger: true
                    text: qsTr("Cancel")
                    onClicked: inspector.cancel()
                }

                Item { Layout.fillWidth: true }

                WfButton {
                    iconName: "help"
                    subtle: true
                    tooltipText: qsTr("Keyboard shortcuts")
                    shortcutHint: "F1"
                    onClicked: help.opened ? help.close() : help.open()
                }
            }

            // Target & snapshot metadata strip.
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: metaStrip.implicitHeight + 16
                color: theme.background

                ColumnLayout {
                    id: metaStrip
                    anchors.fill: parent
                    anchors.margins: 8
                    anchors.leftMargin: 16
                    anchors.rightMargin: 16
                    spacing: 2

                    Label {
                        text: win.target.toString() || qsTr("Choose a file or folder, or drop one here.")
                        textFormat: Text.PlainText
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        color: theme.foreground
                        opacity: win.target.toString() ? 0.9 : 0.58
                        Layout.fillWidth: true
                        elide: Text.ElideMiddle
                    }

                    RowLayout {
                        visible: inspector.summary.timestamp !== undefined
                        Layout.fillWidth: true
                        spacing: 12

                        Label {
                            text: qsTr("Snapshot: %1 · Processes inspected: %2 · Matching: %3")
                                .arg(inspector.summary.timestamp || "")
                                .arg(inspector.summary.scanned || 0)
                                .arg(inspector.rows.length)
                            textFormat: Text.PlainText
                            font.pixelSize: 11
                            color: theme.foreground
                            opacity: 0.65
                        }

                        Label {
                            text: qsTr("Unavailable or incomplete: %1 · Changed or exited: %2")
                                .arg(inspector.summary.unavailable || 0)
                                .arg(inspector.summary.changed || 0)
                            textFormat: Text.PlainText
                            font.pixelSize: 11
                            color: theme.foreground
                            opacity: 0.55
                        }

                        Label {
                            visible: !!inspector.summary.cancelled || !!inspector.summary.limited
                            text: inspector.summary.cancelled
                                ? qsTr("Scan cancelled. These results are partial.")
                                : qsTr("Scan limits reached. These results are partial.")
                            textFormat: Text.PlainText
                            font.pixelSize: 11
                            color: theme.colors.yellow || "#e0af68"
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

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 14

                    WfCard {
                        Layout.preferredWidth: 300
                        Layout.fillHeight: true
                        color: theme.background

                        ListView {
                            id: processes
                            objectName: "inspectorProcesses"
                            anchors.fill: parent
                            anchors.margins: 8
                            clip: true
                            spacing: 4
                            model: inspector.rows
                            currentIndex: count ? 0 : -1
                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                            delegate: Rectangle {
                                id: procRow
                                required property var modelData
                                required property int index
                                readonly property bool selected: ListView.isCurrentItem
                                width: ListView.view.width
                                height: 50
                                radius: Math.min(4, theme.radius)
                                color: procRow.selected
                                    ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                                    : (procMouse.containsMouse ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.05) : "transparent")
                                border.width: procRow.selected ? 1 : 0
                                border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.42)

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    spacing: 1

                                    Label {
                                        Layout.fillWidth: true
                                        text: procRow.modelData.name
                                        textFormat: Text.PlainText
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                        color: theme.foreground
                                        elide: Text.ElideRight
                                    }

                                    Label {
                                        Layout.fillWidth: true
                                        text: qsTr("PID %1 · %2").arg(procRow.modelData.pid).arg(procRow.modelData.owner)
                                        textFormat: Text.PlainText
                                        font.pixelSize: 11
                                        color: theme.foreground
                                        opacity: 0.62
                                        elide: Text.ElideRight
                                    }
                                }

                                MouseArea {
                                    id: procMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: processes.currentIndex = procRow.index
                                }
                            }
                        }

                        Label {
                            anchors.centerIn: parent
                            width: parent.width - 32
                            visible: processes.count === 0
                            text: inspector.busy
                                ? qsTr("Inspecting processes…")
                                : (inspector.summary.timestamp === undefined
                                    ? qsTr("Choose a file or folder, or drop one here.")
                                    : qsTr("No matching processes in this snapshot."))
                            textFormat: Text.PlainText
                            font.pixelSize: 13
                            color: theme.foreground
                            opacity: 0.56
                            wrapMode: Text.Wrap
                            horizontalAlignment: Text.AlignHCenter
                        }
                    }

                    WfCard {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: theme.background

                        ColumnLayout {
                            anchors.fill: parent
                            spacing: 0

                            Rectangle {
                                Layout.fillWidth: true
                                implicitHeight: detailHdr.implicitHeight + 16
                                color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.03)

                                ColumnLayout {
                                    id: detailHdr
                                    anchors.fill: parent
                                    anchors.margins: 8
                                    anchors.leftMargin: 14
                                    anchors.rightMargin: 14
                                    spacing: 2

                                    Label {
                                        text: win.selected
                                            ? qsTr("%1 — PID %2").arg(win.selected.name).arg(win.selected.pid)
                                            : qsTr("Select a process to inspect its file references.")
                                        textFormat: Text.PlainText
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                        color: theme.foreground
                                        Layout.fillWidth: true
                                        wrapMode: Text.WrapAnywhere
                                    }

                                    Label {
                                        visible: !!win.selected
                                        text: win.selected ? qsTr("Owner: %1 (UID %2)").arg(win.selected.owner).arg(win.selected.uid) : ""
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        color: theme.foreground
                                        opacity: 0.62
                                        Layout.fillWidth: true
                                        wrapMode: Text.WrapAnywhere
                                    }

                                    Label {
                                        visible: !!win.selected && !!win.selected.partial
                                        text: qsTr("Some information for this process was unavailable.")
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        color: theme.colors.yellow || "#e0af68"
                                        Layout.fillWidth: true
                                        wrapMode: Text.Wrap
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

                            ScrollView {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true

                                TextArea {
                                    objectName: "inspectorDetails"
                                    leftPadding: 14
                                    rightPadding: 14
                                    topPadding: 12
                                    bottomPadding: 12
                                    text: win.selected ? win.describe(win.selected.uses) : ""
                                    readOnly: true
                                    selectByMouse: true
                                    color: theme.foreground
                                    selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                    selectedTextColor: theme.foreground
                                    font.pixelSize: 13
                                    textFormat: TextEdit.PlainText
                                    wrapMode: TextEdit.WrapAnywhere
                                    background: null
                                    Accessible.name: qsTr("File references")
                                }
                            }
                        }
                    }
                }
            }

            WfStatusBar {
                statusText: inspector.busy ? qsTr("Working…") : (processes.count > 0 ? qsTr("Ready") : qsTr("Idle"))
                statusTone: processes.count > 0 ? "active" : "idle"
                message: inspector.message
            }
        }
    }

    WfHelpOverlay {
        id: help
        objectName: "inspectorHelp"
        rtl: win.rightToLeft
        heading: qsTr("Falcon shortcuts")
        summary: qsTr("Read-only process snapshot for a file or folder across open handles, working directories, executables, and memory mappings. Falcon never kills processes or requests elevated permissions.")
        shortcuts: [
            { keys: "Ctrl+O", action: qsTr("Select file…") },
            { keys: "F5", action: qsTr("Refresh") },
            { keys: "? / F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Escape", action: qsTr("Close") }
        ]
    }
}
