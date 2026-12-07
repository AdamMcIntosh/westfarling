import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1080; height: 820
    minimumWidth: 900; minimumHeight: 720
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
        if (action === "new") environmentProfiles.newProfile()
        else if (action === "load") environmentProfiles.load(name)
        else if (action === "import") environmentImportPicker.openFile()
        else if (action === "close") { allowClose = true; win.close() }
    }
    function request(action, name) {
        if (environmentProfiles.dirty) { pendingAction = action; pendingName = name || ""; discard.open() }
        else proceed(action, name || "")
    }
    function preview() { if (environmentProfiles.preview()) confirmation.open() }
    onClosing: function(event) {
        if (environmentProfiles.dirty && !allowClose) { event.accepted = false; request("close", "") }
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
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.open() }

    component ActionButton: Button { Material.roundedScale: theme.radius }
    component PlainLabel: Label { textFormat: Text.PlainText; wrapMode: Text.Wrap }
    component PanelDialog: Dialog {
        anchors.centerIn: Overlay.overlay
        width: Math.min(660, win.width - 48)
        modal: true; focus: true
        Material.roundedScale: theme.radius
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
    }
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 24; spacing: 12
            RowLayout {
                PlainLabel { text: qsTr("Gecko — Environment Profiles"); font.pixelSize: 24; font.bold: true; Layout.fillWidth: true }
                ActionButton { text: qsTr("Help"); onClicked: help.open() }
            }
            PlainLabel { Layout.fillWidth: true; text: qsTr("Launch an app with its own environment. Your desktop and shell settings stay unchanged.") }
            RowLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; spacing: 24
                ColumnLayout {
                    Layout.preferredWidth: 220; Layout.fillHeight: true
                    PlainLabel { text: qsTr("Saved profiles"); font.bold: true }
                    ListView {
                        id: profileList; objectName: "geckoProfiles"
                        Layout.fillWidth: true; Layout.fillHeight: true
                        clip: true; model: environmentProfiles.profiles
                        delegate: ItemDelegate {
                            required property string modelData
                            width: ListView.view.width
                            text: modelData
                            highlighted: environmentProfiles.draft.name === modelData
                            onClicked: win.request("load", modelData)
                        }
                        PlainLabel { anchors.centerIn: parent; width: parent.width; visible: profileList.count === 0; text: qsTr("Create a profile to get started.") }
                        ScrollBar.vertical: ScrollBar {}
                    }
                    RowLayout {
                        ActionButton { text: qsTr("New"); onClicked: win.request("new", "") }
                        ActionButton { text: qsTr("Import"); onClicked: win.request("import", "") }
                    }
                    ActionButton { text: qsTr("Duplicate draft"); onClicked: duplicate.open() }
                }
                ScrollView {
                    id: editorScroll
                    Layout.fillWidth: true; Layout.fillHeight: true; contentWidth: availableWidth; clip: true
                    ColumnLayout {
                        width: editorScroll.availableWidth; spacing: 10
                        TextField {
                            objectName: "geckoName"; Layout.fillWidth: true; Material.roundedScale: theme.radius
                            placeholderText: qsTr("Profile name (for example, project-dev)")
                            text: environmentProfiles.draft.name
                            onTextEdited: environmentProfiles.setField("name", text)
                        }
                        RowLayout {
                            TextField {
                                objectName: "geckoProgram"; Layout.fillWidth: true; Material.roundedScale: theme.radius
                                placeholderText: qsTr("Executable name or absolute path")
                                text: environmentProfiles.draft.program
                                onTextEdited: environmentProfiles.setField("program", text)
                            }
                            ActionButton { text: qsTr("Use terminal"); onClicked: environmentProfiles.useTerminal() }
                        }
                        RowLayout {
                            TextField {
                                objectName: "geckoDirectory"; Layout.fillWidth: true; Material.roundedScale: theme.radius
                                placeholderText: qsTr("Working folder (blank uses your home folder)")
                                text: environmentProfiles.draft.directory
                                onTextEdited: environmentProfiles.setField("directory", text)
                            }
                            ActionButton { text: qsTr("Browse"); onClicked: environmentFolderPicker.openFolder() }
                        }
                        PlainLabel { text: qsTr("Arguments — one literal argument per line, without shell quoting"); Layout.fillWidth: true }
                        ScrollView {
                            Layout.fillWidth: true; Layout.preferredHeight: 100
                            TextArea {
                                objectName: "geckoArguments"; wrapMode: TextEdit.Wrap; selectByMouse: true; textFormat: TextEdit.PlainText
                                text: environmentProfiles.draft.arguments
                                onTextChanged: if (activeFocus) environmentProfiles.setField("arguments", text)
                            }
                        }
                        PlainLabel { text: qsTr("Variables — NAME=value to set, unset NAME to remove"); Layout.fillWidth: true }
                        ScrollView {
                            Layout.fillWidth: true; Layout.preferredHeight: 170
                            TextArea {
                                objectName: "geckoVariables"; wrapMode: TextEdit.Wrap; selectByMouse: true; textFormat: TextEdit.PlainText
                                placeholderText: "APP_MODE=development\nunset DEBUG"
                                text: environmentProfiles.draft.variables
                                onTextChanged: if (activeFocus) environmentProfiles.setField("variables", text)
                            }
                        }
                        PlainLabel { Layout.fillWidth: true; text: qsTr("Values are literal: no $VARIABLE, ~, or command expansion. Profiles and exports store values as plain text.") }
                    }
                }
            }
            PlainLabel { Layout.fillWidth: true; text: environmentProfiles.message; visible: text.length > 0 }
            RowLayout {
                PlainLabel { Layout.fillWidth: true; text: environmentProfiles.dirty ? qsTr("Unsaved changes") : "" }
                ActionButton { text: qsTr("Delete"); onClicked: deletion.open() }
                ActionButton { text: qsTr("Export draft"); onClicked: environmentExportPicker.openFolder() }
                ActionButton { text: qsTr("Save"); onClicked: environmentProfiles.save(environmentProfiles.draft.name) }
                ActionButton { text: qsTr("Review launch"); onClicked: win.preview() }
            }
        }
    }
    PanelDialog {
        id: confirmation; objectName: "geckoConfirmation"
        title: qsTr("Review launch")
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: environmentProfiles.launch()
        contentItem: ColumnLayout {
            LayoutMirroring.enabled: win.rightToLeft; LayoutMirroring.childrenInherit: true
            ScrollView {
                Layout.fillWidth: true; Layout.preferredHeight: Math.min(330, win.height - 330); contentWidth: availableWidth
                TextArea { readOnly: true; selectByMouse: true; wrapMode: TextEdit.Wrap; textFormat: TextEdit.PlainText; text: environmentProfiles.review }
            }
            PlainLabel { Layout.fillWidth: true; text: qsTr("OK starts this process. An app that reuses an existing window, or a terminal that starts a shell, may override these values. Closing Gecko does not stop launched apps.") }
        }
    }
    PanelDialog {
        id: discard; objectName: "geckoDiscard"
        title: qsTr("Discard unsaved changes?")
        standardButtons: Dialog.Discard | Dialog.Cancel
        onDiscarded: win.proceed(win.pendingAction, win.pendingName)
        contentItem: PlainLabel { text: qsTr("Your draft has not been saved.") }
    }
    PanelDialog {
        id: duplicate; objectName: "geckoDuplicate"
        title: qsTr("Save a copy")
        standardButtons: Dialog.Save | Dialog.Cancel
        onOpened: { copyName.text = ""; copyName.forceActiveFocus() }
        onAccepted: environmentProfiles.saveCopy(copyName.text)
        contentItem: TextField { id: copyName; placeholderText: qsTr("New profile name"); Material.roundedScale: theme.radius }
    }
    PanelDialog {
        id: deletion
        title: qsTr("Delete saved profile?")
        standardButtons: Dialog.Yes | Dialog.Cancel
        onAccepted: environmentProfiles.remove(environmentProfiles.draft.name)
        contentItem: PlainLabel { text: qsTr("This removes the saved profile and discards its draft. Running applications are unaffected.") }
    }
    PanelDialog {
        id: help
        title: qsTr("Gecko shortcuts")
        standardButtons: Dialog.Close
        contentItem: PlainLabel { text: qsTr("Ctrl+N: new profile\nCtrl+S: save\nCtrl+D: save a copy\nCtrl+Enter: review launch\nCtrl+W / Ctrl+Q: close\nF1 / Ctrl+?: help\n\nBlank argument text means no arguments. Otherwise every line is an argument, including a trailing empty line. Blank variable lines are ignored. NAME= sets an empty value. No scripts run during import or save.") }
    }
}
