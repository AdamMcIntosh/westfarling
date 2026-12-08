import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1080
    height: 780
    minimumWidth: 840
    minimumHeight: 640
    visible: true
    title: qsTr("Gecko — Environment Profiles")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property string pendingAction: ""
    property string pendingName: ""
    property bool allowClose: false

    function proceed(action, name) {
        if (action === "new")
            environmentProfiles.newProfile()
        else if (action === "load")
            environmentProfiles.load(name)
        else if (action === "import")
            environmentImportPicker.openFile()
        else if (action === "close") {
            allowClose = true
            win.close()
        }
    }
    function request(action, name) {
        if (environmentProfiles.dirty) {
            pendingAction = action
            pendingName = name || ""
            discard.open()
        } else {
            proceed(action, name || "")
        }
    }
    function preview() {
        if (environmentProfiles.preview())
            confirmation.open()
    }

    onClosing: function(event) {
        if (environmentProfiles.dirty && !allowClose) {
            event.accepted = false
            request("close", "")
        }
    }

    Connections { target: environmentImportPicker; function onSelected(urls) { if (urls.length) environmentProfiles.importProfile(urls[0]) } }
    Connections { target: environmentExportPicker; function onSelected(urls) { if (urls.length) environmentProfiles.exportProfile(urls[0]) } }
    Connections { target: environmentFolderPicker; function onSelected(urls) { if (urls.length) environmentProfiles.setFolder(urls[0]) } }

    Shortcut { sequence: "Ctrl+N"; onActivated: win.request("new", "") }
    Shortcut { sequence: "Ctrl+S"; onActivated: environmentProfiles.save(environmentProfiles.draft.name) }
    Shortcut { sequence: "Ctrl+D"; onActivated: duplicate.open() }
    Shortcut { sequence: "Ctrl+Return"; enabled: !confirmation.visible; onActivated: win.preview() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.opened ? help.close() : help.open() }

    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        ColumnLayout {
            anchors.fill: parent
            spacing: 0

            WfTopBar {
                iconName: "terminal"
                title: qsTr("Gecko")

                WfButton {
                    iconName: "plus"
                    compact: true
                    text: qsTr("New")
                    shortcutHint: "Ctrl+N"
                    onClicked: win.request("new", "")
                }

                WfButton {
                    iconName: "upload"
                    compact: true
                    text: qsTr("Import")
                    onClicked: win.request("import", "")
                }

                WfButton {
                    iconName: "copy"
                    compact: true
                    text: qsTr("Duplicate draft")
                    shortcutHint: "Ctrl+D"
                    onClicked: duplicate.open()
                }

                WfButton {
                    iconName: "save"
                    compact: true
                    text: qsTr("Export draft")
                    onClicked: environmentExportPicker.openFolder()
                }

                Item { Layout.fillWidth: true }

                WfButton {
                    iconName: "clear"
                    compact: true
                    subtle: true
                    danger: true
                    text: qsTr("Delete")
                    onClicked: deletion.open()
                }

                WfButton {
                    iconName: "save"
                    compact: true
                    text: qsTr("Save")
                    shortcutHint: "Ctrl+S"
                    onClicked: environmentProfiles.save(environmentProfiles.draft.name)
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

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 0

                // Left saved-profiles rail.
                Rectangle {
                    Layout.preferredWidth: 236
                    Layout.fillHeight: true
                    color: theme.background

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 8

                        Label {
                            text: qsTr("Saved profiles")
                            textFormat: Text.PlainText
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                            color: theme.foreground
                            opacity: 0.75
                        }

                        ListView {
                            id: profileList
                            objectName: "geckoProfiles"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 4
                            model: environmentProfiles.profiles
                            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                            delegate: Rectangle {
                                id: gRow
                                required property string modelData
                                readonly property bool activeItem: environmentProfiles.draft.name === gRow.modelData
                                width: ListView.view.width
                                height: 36
                                radius: Math.min(4, theme.radius)
                                color: gRow.activeItem
                                    ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.16)
                                    : (gMouse.containsMouse ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.06) : "transparent")
                                border.width: gRow.activeItem ? 1 : 0
                                border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.42)

                                Label {
                                    anchors.fill: parent
                                    anchors.leftMargin: 10
                                    anchors.rightMargin: 10
                                    verticalAlignment: Text.AlignVCenter
                                    text: gRow.modelData
                                    textFormat: Text.PlainText
                                    font.pixelSize: 13
                                    font.weight: gRow.activeItem ? Font.DemiBold : Font.Normal
                                    color: gRow.activeItem ? theme.accent : theme.foreground
                                    elide: Text.ElideRight
                                }

                                MouseArea {
                                    id: gMouse
                                    anchors.fill: parent
                                    hoverEnabled: true
                                    cursorShape: Qt.PointingHandCursor
                                    onClicked: win.request("load", gRow.modelData)
                                }
                            }

                            Label {
                                anchors.centerIn: parent
                                width: parent.width - 16
                                visible: profileList.count === 0
                                text: qsTr("Create a profile to get started.")
                                textFormat: Text.PlainText
                                font.pixelSize: 12
                                color: theme.foreground
                                opacity: 0.56
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.Wrap
                            }
                        }
                    }

                    Rectangle {
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.right: parent.right
                        width: 1
                        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.09)
                    }
                }

                // Right profile editor stage.
                WfStageBackdrop {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    ScrollView {
                        id: editorScroll
                        anchors.fill: parent
                        anchors.margins: 16
                        contentWidth: availableWidth
                        clip: true

                        WfCard {
                            width: editorScroll.availableWidth
                            implicitHeight: edCol.implicitHeight + 36
                            color: theme.background

                            ColumnLayout {
                                id: edCol
                                anchors.fill: parent
                                anchors.margins: 18
                                spacing: 10

                                WfTextField {
                                    objectName: "geckoName"
                                    Layout.fillWidth: true
                                    placeholderText: qsTr("Profile name (for example, project-dev)")
                                    text: environmentProfiles.draft.name
                                    onTextEdited: environmentProfiles.setField("name", text)
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    WfTextField {
                                        objectName: "geckoProgram"
                                        Layout.fillWidth: true
                                        placeholderText: qsTr("Executable name or absolute path")
                                        text: environmentProfiles.draft.program
                                        onTextEdited: environmentProfiles.setField("program", text)
                                    }

                                    WfButton {
                                        iconName: "terminal"
                                        text: qsTr("Use terminal")
                                        onClicked: environmentProfiles.useTerminal()
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 8

                                    WfTextField {
                                        objectName: "geckoDirectory"
                                        Layout.fillWidth: true
                                        placeholderText: qsTr("Working folder (blank uses your home folder)")
                                        text: environmentProfiles.draft.directory
                                        onTextEdited: environmentProfiles.setField("directory", text)
                                    }

                                    WfButton {
                                        iconName: "folder"
                                        text: qsTr("Browse")
                                        onClicked: environmentFolderPicker.openFolder()
                                    }
                                }

                                Label {
                                    text: qsTr("Arguments — one literal argument per line, without shell quoting")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                    opacity: 0.8
                                    Layout.fillWidth: true
                                }

                                WfCard {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 96
                                    recessed: true

                                    ScrollView {
                                        anchors.fill: parent
                                        clip: true

                                        TextArea {
                                            objectName: "geckoArguments"
                                            leftPadding: 12
                                            rightPadding: 12
                                            topPadding: 8
                                            bottomPadding: 8
                                            wrapMode: TextEdit.Wrap
                                            selectByMouse: true
                                            textFormat: TextEdit.PlainText
                                            color: theme.foreground
                                            selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                            selectedTextColor: theme.foreground
                                            font.family: "monospace"
                                            font.pixelSize: 13
                                            background: null
                                            text: environmentProfiles.draft.arguments
                                            onTextChanged: {
                                                if (activeFocus)
                                                    environmentProfiles.setField("arguments", text)
                                            }
                                        }
                                    }
                                }

                                Label {
                                    text: qsTr("Variables — NAME=value to set, unset NAME to remove")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                    opacity: 0.8
                                    Layout.fillWidth: true
                                }

                                WfCard {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 165
                                    recessed: true

                                    ScrollView {
                                        anchors.fill: parent
                                        clip: true

                                        TextArea {
                                            objectName: "geckoVariables"
                                            leftPadding: 12
                                            rightPadding: 12
                                            topPadding: 8
                                            bottomPadding: 8
                                            wrapMode: TextEdit.Wrap
                                            selectByMouse: true
                                            textFormat: TextEdit.PlainText
                                            color: theme.foreground
                                            selectionColor: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)
                                            selectedTextColor: theme.foreground
                                            font.family: "monospace"
                                            font.pixelSize: 13
                                            placeholderText: "APP_MODE=development\nunset DEBUG"
                                            placeholderTextColor: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.4)
                                            background: null
                                            text: environmentProfiles.draft.variables
                                            onTextChanged: {
                                                if (activeFocus)
                                                    environmentProfiles.setField("variables", text)
                                            }
                                        }
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Values are literal: no $VARIABLE, ~, or command expansion. Profiles and exports store values as plain text.")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    color: theme.foreground
                                    opacity: 0.58
                                    wrapMode: Text.Wrap
                                }
                            }
                        }
                    }
                }
            }

            WfStatusBar {
                statusText: environmentProfiles.dirty ? qsTr("Unsaved changes") : qsTr("Ready")
                statusTone: environmentProfiles.dirty ? "warning" : "active"
                message: environmentProfiles.message

                WfButton {
                    iconName: "play"
                    compact: true
                    primary: true
                    text: qsTr("Review launch")
                    shortcutHint: "Ctrl+Enter"
                    onClicked: win.preview()
                }
            }
        }
    }

    WfDialog {
        id: confirmation
        objectName: "geckoConfirmation"
        title: qsTr("Review launch")
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: environmentProfiles.launch()
        contentItem: ColumnLayout {
            LayoutMirroring.enabled: win.rightToLeft
            LayoutMirroring.childrenInherit: true
            spacing: 10

            WfCard {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(280, win.height - 320)
                recessed: true

                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 8
                    contentWidth: availableWidth
                    clip: true

                    TextArea {
                        readOnly: true
                        selectByMouse: true
                        wrapMode: TextEdit.Wrap
                        textFormat: TextEdit.PlainText
                        color: theme.foreground
                        font.family: "monospace"
                        font.pixelSize: 12
                        background: null
                        text: environmentProfiles.review
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("OK starts this process. An app that reuses an existing window, or a terminal that starts a shell, may override these values. Closing Gecko does not stop launched apps.")
                textFormat: Text.PlainText
                font.pixelSize: 12
                color: theme.foreground
                opacity: 0.68
                wrapMode: Text.Wrap
            }
        }
    }

    WfDialog {
        id: discard
        objectName: "geckoDiscard"
        title: qsTr("Discard unsaved changes?")
        standardButtons: Dialog.Discard | Dialog.Cancel
        onDiscarded: win.proceed(win.pendingAction, win.pendingName)
        contentItem: Label {
            text: qsTr("Your draft has not been saved.")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rightToLeft
        }
    }

    WfDialog {
        id: duplicate
        objectName: "geckoDuplicate"
        title: qsTr("Save a copy")
        standardButtons: Dialog.Save | Dialog.Cancel
        onOpened: {
            copyName.text = ""
            copyName.forceActiveFocus()
        }
        onAccepted: environmentProfiles.saveCopy(copyName.text)
        contentItem: WfTextField {
            id: copyName
            placeholderText: qsTr("New profile name")
            LayoutMirroring.enabled: win.rightToLeft
        }
    }

    WfDialog {
        id: deletion
        title: qsTr("Delete saved profile?")
        standardButtons: Dialog.Yes | Dialog.Cancel
        onAccepted: environmentProfiles.remove(environmentProfiles.draft.name)
        contentItem: Label {
            text: qsTr("This removes the saved profile and discards its draft. Running applications are unaffected.")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rightToLeft
        }
    }

    WfHelpOverlay {
        id: help
        rtl: win.rightToLeft
        heading: qsTr("Gecko shortcuts")
        summary: qsTr("Launch applications or terminals with child-only literal environment variables and arguments, keeping your desktop and shell configuration untouched.")
        shortcuts: [
            { keys: "Ctrl+N", action: qsTr("New") },
            { keys: "Ctrl+S", action: qsTr("Save") },
            { keys: "Ctrl+D", action: qsTr("Save a copy") },
            { keys: "Ctrl+Enter", action: qsTr("Review launch") },
            { keys: "F1 / Ctrl+?", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Ctrl+W / Ctrl+Q", action: qsTr("Close") }
        ]
    }
}
