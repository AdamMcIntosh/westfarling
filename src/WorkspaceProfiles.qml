import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1120
    height: 780
    minimumWidth: 860
    minimumHeight: 620
    visible: true
    title: qsTr("Squirrel — Workspaces")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    property bool allowClose: false
    property string pendingLoad: ""
    property string discardAction: ""
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft

    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    onClosing: function(event) {
        if (workspaceProfiles.busy)
            event.accepted = false
        else if ((workspaceProfiles.dirty || workspaceProfiles.pending) && !allowClose) {
            event.accepted = false
            win.discardAction = "close"
            discard.open()
        }
    }

    function requestReplace(action) {
        win.discardAction = action
        if (workspaceProfiles.dirty || workspaceProfiles.pending)
            discard.open()
        else
            win.replaceDraft()
    }
    function replaceDraft() {
        if (win.discardAction === "new")
            workspaceProfiles.newProfile()
        else if (win.discardAction === "load")
            workspaceProfiles.load(win.pendingLoad)
        else {
            win.allowClose = true
            win.close()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        WfTopBar {
            iconName: "grid"
            title: qsTr("Squirrel")

            WfComboBox {
                id: savedProfiles
                Layout.preferredWidth: 180
                model: workspaceProfiles.profiles
                textRole: "name"
                valueRole: "file"
                enabled: !workspaceProfiles.busy
            }

            WfButton {
                compact: true
                text: qsTr("Load profile")
                enabled: savedProfiles.currentIndex >= 0 && !workspaceProfiles.busy
                onClicked: {
                    win.pendingLoad = savedProfiles.currentValue
                    win.requestReplace("load")
                }
            }

            WfButton {
                iconName: "plus"
                compact: true
                text: qsTr("New profile")
                enabled: !workspaceProfiles.busy
                onClicked: win.requestReplace("new")
            }

            WfTextField {
                id: profileName
                objectName: "workspaceName"
                Layout.preferredWidth: 180
                implicitHeight: 32
                text: workspaceProfiles.name
                placeholderText: qsTr("Profile name")
                maximumLength: 80
                enabled: !workspaceProfiles.busy
                onTextEdited: workspaceProfiles.setName(text)
            }

            WfButton {
                iconName: "save"
                compact: true
                text: qsTr("Save new copy")
                shortcutHint: "Ctrl+S"
                enabled: !workspaceProfiles.busy
                onClicked: workspaceProfiles.save()
            }

            Item { Layout.fillWidth: true }

            WfButton {
                iconName: "refresh"
                subtle: true
                compact: true
                tooltipText: qsTr("Refresh")
                shortcutHint: "Ctrl+R"
                enabled: !workspaceProfiles.busy
                onClicked: workspaceProfiles.refresh()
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

        // Application adder bar.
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
                    id: apps
                    Layout.fillWidth: true
                    model: workspaceProfiles.catalog
                    textRole: "name"
                    valueRole: "id"
                    enabled: !workspaceProfiles.busy && !workspaceProfiles.pending
                }

                WfButton {
                    iconName: "plus"
                    primary: workspaceProfiles.entries.length === 0
                    text: qsTr("Add application")
                    enabled: apps.enabled && apps.currentIndex >= 0
                    onClicked: workspaceProfiles.addEntry(apps.currentValue)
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

            ScrollView {
                id: scroller
                anchors.fill: parent
                anchors.margins: 16
                clip: true
                contentWidth: availableWidth
                visible: workspaceProfiles.entries.length > 0

                ColumnLayout {
                    width: scroller.availableWidth
                    spacing: 10

                    Repeater {
                        model: workspaceProfiles.entries
                        delegate: WfCard {
                            id: entry
                            required property var modelData
                            required property int index
                            Layout.fillWidth: true
                            implicitHeight: entryCol.implicitHeight + 24
                            color: theme.background

                            ColumnLayout {
                                id: entryCol
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 8

                                RowLayout {
                                    Layout.fillWidth: true

                                    Label {
                                        Layout.fillWidth: true
                                        text: entry.modelData.desktop
                                        textFormat: Text.PlainText
                                        font.pixelSize: 13
                                        font.weight: Font.DemiBold
                                        color: theme.foreground
                                    }

                                    WfButton {
                                        iconName: "clear"
                                        compact: true
                                        subtle: true
                                        danger: true
                                        text: qsTr("Remove")
                                        enabled: !workspaceProfiles.busy && !workspaceProfiles.pending
                                        onClicked: workspaceProfiles.removeEntry(entry.index)
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    WfTextField {
                                        Layout.fillWidth: true
                                        text: entry.modelData.class
                                        placeholderText: qsTr("Exact initial window class (optional)")
                                        maximumLength: 256
                                        enabled: !workspaceProfiles.busy && !workspaceProfiles.pending
                                        onEditingFinished: workspaceProfiles.setEntry(entry.index, "class", text)
                                    }

                                    WfComboBox {
                                        Layout.preferredWidth: 200
                                        model: workspaceProfiles.windowClasses
                                        currentIndex: -1
                                        displayText: qsTr("Use an open app class")
                                        enabled: !workspaceProfiles.busy && !workspaceProfiles.pending
                                        onActivated: workspaceProfiles.setEntry(entry.index, "class", currentText)
                                    }

                                    WfComboBox {
                                        id: targetPicker
                                        Layout.fillWidth: true
                                        model: [{key: "", label: qsTr("Launch or reuse without moving")}].concat(workspaceProfiles.targets)
                                        textRole: "label"
                                        valueRole: "key"
                                        currentIndex: {
                                            for (let i = 0; i < model.length; ++i)
                                                if (model[i].key === entry.modelData.target)
                                                    return i
                                            return -1
                                        }
                                        displayText: currentIndex >= 0 ? currentText : qsTr("Saved monitor is disconnected")
                                        enabled: !workspaceProfiles.busy && !workspaceProfiles.pending
                                        onActivated: workspaceProfiles.setEntry(entry.index, "target", currentValue)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            Item {
                anchors.fill: parent
                visible: workspaceProfiles.entries.length === 0

                ColumnLayout {
                    anchors.centerIn: parent
                    width: Math.min(480, parent.width - 48)
                    spacing: 12

                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: 48
                        Layout.preferredHeight: 48
                        radius: Math.min(6, theme.radius)
                        color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                        border.width: 1
                        border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.32)

                        WfIcon {
                            anchors.centerIn: parent
                            name: "grid"
                            size: 22
                            color: theme.accent
                        }
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: qsTr("Build a workspace app group")
                        textFormat: Text.PlainText
                        font.pixelSize: 20
                        font.weight: Font.DemiBold
                        color: theme.foreground
                        wrapMode: Text.Wrap
                    }

                    Label {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: qsTr("Add installed applications above. Bowerbird can create a custom launcher with explicit arguments when needed.")
                        textFormat: Text.PlainText
                        font.pixelSize: 13
                        color: theme.foreground
                        opacity: 0.65
                        wrapMode: Text.Wrap
                    }
                }
            }
        }

        WfStatusBar {
            statusText: workspaceProfiles.busy ? qsTr("Working…") : (workspaceProfiles.pending ? qsTr("Review placement") : qsTr("Ready"))
            statusTone: workspaceProfiles.pending ? "warning" : (workspaceProfiles.entries.length > 0 ? "active" : "idle")
            message: workspaceProfiles.message.length > 0
                ? workspaceProfiles.message
                : (workspaceProfiles.pending
                    ? qsTr("Placement is pending. Apps stay open if you finish or cancel this session.")
                    : qsTr("Matching uses the exact initial window class. An existing window is reused; the review identifies it by title and address."))

            WfButton {
                visible: workspaceProfiles.busy
                iconName: "stop"
                compact: true
                danger: true
                text: qsTr("Cancel operation")
                onClicked: workspaceProfiles.cancel()
            }

            WfButton {
                visible: workspaceProfiles.pending
                compact: true
                text: qsTr("Finish session")
                enabled: !workspaceProfiles.busy
                onClicked: workspaceProfiles.finishSession()
            }

            WfButton {
                objectName: "workspaceReview"
                iconName: "play"
                compact: true
                primary: true
                text: workspaceProfiles.pending ? qsTr("Review placement") : qsTr("Review launches")
                shortcutHint: "Ctrl+Enter"
                enabled: !workspaceProfiles.busy && workspaceProfiles.entries.length > 0
                onClicked: workspaceProfiles.pending ? workspaceProfiles.previewPlacement() : workspaceProfiles.previewLaunch()
            }
        }
    }

    Connections { target: workspaceProfiles; function onReviewReady() { reviewDialog.open() } }

    WfDialog {
        id: reviewDialog
        objectName: "workspaceReviewDialog"
        title: workspaceProfiles.reviewKind === "placement" ? qsTr("Move these windows?") : qsTr("Launch or reuse these apps?")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: ColumnLayout {
            LayoutMirroring.enabled: win.rtl
            LayoutMirroring.childrenInherit: true
            spacing: 10

            Label {
                Layout.fillWidth: true
                text: qsTr("Actions run in order. Cancellation or failure leaves earlier launches and moves in place. No applications are closed.")
                textFormat: Text.PlainText
                font.pixelSize: 12
                color: theme.foreground
                opacity: 0.72
                wrapMode: Text.Wrap
            }

            WfCard {
                Layout.fillWidth: true
                Layout.preferredHeight: 240
                recessed: true

                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 8
                    clip: true
                    contentWidth: availableWidth

                    TextArea {
                        text: workspaceProfiles.review
                        textFormat: TextEdit.PlainText
                        wrapMode: TextEdit.Wrap
                        readOnly: true
                        color: theme.foreground
                        font.pixelSize: 12
                        background: null
                    }
                }
            }
        }
        onAccepted: workspaceProfiles.confirm()
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rtl
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    WfDialog {
        id: discard
        title: qsTr("Discard draft or pending placement?")
        standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: Label {
            text: qsTr("Unsaved profile edits and pending window choices will be discarded. Already opened apps stay open.")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rtl
        }
        onAccepted: win.replaceDraft()
        Component.onCompleted: {
            footer.LayoutMirroring.enabled = win.rtl
            footer.LayoutMirroring.childrenInherit = true
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rtl
        heading: qsTr("Squirrel shortcuts")
        summary: qsTr("Save reusable groups of up to 12 installed desktop apps, review launches first, then review actual Hyprland windows before moving them to target monitors and workspaces.")
        shortcuts: [
            { keys: "Ctrl+S", action: qsTr("Save new copy") },
            { keys: "Ctrl+R", action: qsTr("Refresh") },
            { keys: "Ctrl+Enter", action: qsTr("Review launches") },
            { keys: "F1 / Ctrl+?", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Ctrl+W / Ctrl+Q", action: qsTr("Close") }
        ]
    }

    Shortcut { sequence: "Ctrl+S"; enabled: !workspaceProfiles.busy; onActivated: workspaceProfiles.save() }
    Shortcut { sequence: "Ctrl+R"; enabled: !workspaceProfiles.busy; onActivated: workspaceProfiles.refresh() }
    Shortcut { sequence: "Ctrl+Return"; enabled: !workspaceProfiles.busy; onActivated: workspaceProfiles.pending ? workspaceProfiles.previewPlacement() : workspaceProfiles.previewLaunch() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.opened ? help.close() : help.open() }
    Component.onCompleted: workspaceProfiles.refresh()
}
