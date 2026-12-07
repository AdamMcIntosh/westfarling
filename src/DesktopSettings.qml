import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1120; height: 820
    minimumWidth: 900; minimumHeight: 700
    visible: true
    title: qsTr("Bowerbird — Desktop Settings")
    color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    property bool restoring: false
    property bool discardClose: false
    property string pendingTheme: ""
    property string pendingProfile: ""
    property string exportName: ""
    property bool allowClose: false
    Component.onCompleted: desktopSettings.reload()
    onClosing: function(event) {
        if (desktopSettings.busy) event.accepted = false
        else if (desktopSettings.dirty && !allowClose) { event.accepted = false; discardClose = true; discard.open() }
    }
    function previewColor(key, fallback) {
        const value = desktopSettings.palette[key]
        return /^#[0-9a-fA-F]{6}$/.test(value || "") ? value : fallback
    }
    function loadTheme(name) {
        if (desktopSettings.dirty) { pendingProfile = ""; pendingTheme = name; discardClose = false; discard.open() }
        else desktopSettings.loadTheme(name)
    }
    function loadProfile(name) {
        if (desktopSettings.dirty) { pendingProfile = name; discardClose = false; discard.open() }
        else desktopSettings.loadProfile(name)
    }
    Connections { target: settingsImportPicker; function onSelected(urls) { if (urls.length > 0) desktopSettings.importProfile(urls[0]) } }
    Connections { target: settingsExportPicker; function onSelected(urls) { if (urls.length > 0) desktopSettings.exportProfile(win.exportName, urls[0]) } }
    function review(restore) {
        restoring = restore
        if (restore) desktopSettings.previewRestore(); else desktopSettings.previewApply()
    }
    Connections {
        target: desktopSettings
        function onChanged() { if (desktopSettings.review.length > 0 && !confirmation.visible) confirmation.open() }
    }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+S"; enabled: !desktopSettings.busy; onActivated: naming.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+N"; enabled: !desktopSettings.busy; onActivated: { if (tabs.currentIndex === 3) newLauncher.open(); else if (tabs.currentIndex === 4) { profileNaming.duplicate = false; profileNaming.open() } else naming.open() } }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+2"; onActivated: tabs.currentIndex = 1 }
    Shortcut { sequence: "Ctrl+5"; onActivated: tabs.currentIndex = 4 }
    Shortcut { sequence: "Ctrl+4"; onActivated: tabs.currentIndex = 3 }
    Shortcut { sequence: "Ctrl+3"; onActivated: tabs.currentIndex = 2 }
    Shortcut { sequence: "Ctrl+1"; onActivated: tabs.currentIndex = 0 }
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 24; spacing: 12
            RowLayout {
                Label { text: qsTr("Bowerbird — Desktop Settings"); font.pixelSize: 24; font.bold: true; Layout.fillWidth: true; wrapMode: Text.Wrap }
                BusyIndicator { running: desktopSettings.busy; visible: running; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
                Button { text: qsTr("Help"); onClicked: help.open(); Material.roundedScale: theme.radius }
            }
            Label { text: qsTr("Personalize the whole desktop. Changes apply only after review."); Layout.fillWidth: true; wrapMode: Text.Wrap }
            TabBar {
                id: tabs; Layout.fillWidth: true
                onCurrentIndexChanged: { if (currentIndex === 4) desktopSettings.refreshProfiles(); else if (currentIndex === 3) desktopSettings.refreshApps(); else if (currentIndex > 0 && !desktopSettings.settingsReady && !desktopSettings.busy) desktopSettings.refreshSettings() }
                TabButton { text: qsTr("Theme") }
                TabButton { text: qsTr("Desktop") }
                TabButton { text: qsTr("Default apps") }
                TabButton { text: qsTr("Applications") }
                TabButton { text: qsTr("Profiles") }
            }
            StackLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; currentIndex: tabs.currentIndex
                Item {
                    RowLayout {
                        anchors.fill: parent; spacing: 24
                        ColumnLayout {
                            Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                            RowLayout {
                                ComboBox { id: sourceTheme; objectName: "themeSource"; model: desktopSettings.themes; currentIndex: Math.max(0, desktopSettings.themes.indexOf(desktopSettings.themeName)); Layout.fillWidth: true; enabled: !desktopSettings.busy; Material.roundedScale: theme.radius }
                                Button { text: qsTr("Load theme"); enabled: !desktopSettings.busy && sourceTheme.currentIndex >= 0; onClicked: win.loadTheme(sourceTheme.currentText); Material.roundedScale: theme.radius }
                            }
                            Label { text: desktopSettings.themeName + (desktopSettings.dirty ? qsTr(" — edited") : ""); Layout.fillWidth: true; wrapMode: Text.Wrap }
                            ComboBox {
                                textRole: "label"; valueRole: "value"; model: [{label: qsTr("Dark"), value: "dark"}, {label: qsTr("Light"), value: "light"}]; currentIndex: desktopSettings.palette.mode === "light" ? 1 : 0
                                enabled: !desktopSettings.busy; onActivated: desktopSettings.setColor("mode", currentValue)
                                Accessible.name: qsTr("Palette mode"); Material.roundedScale: theme.radius
                            }
                            ListView {
                                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                                model: desktopSettings.colorNames
                                ScrollBar.vertical: ScrollBar {}
                                delegate: RowLayout {
                                    required property string modelData
                                    width: ListView.view.width; height: 54; spacing: 10
                                    Rectangle { Layout.preferredWidth: 28; Layout.preferredHeight: 28; color: /^#[0-9a-fA-F]{6}$/.test(desktopSettings.palette[modelData]) ? desktopSettings.palette[modelData] : "transparent"; border.color: theme.foreground; border.width: 1; radius: Math.min(4, theme.radius) }
                                    Label { text: modelData.replace(/_/g, " "); Layout.fillWidth: true; elide: Text.ElideRight }
                                    TextField { objectName: "palette_" + modelData; text: desktopSettings.palette[modelData] || ""; maximumLength: 7; Layout.preferredWidth: 120; enabled: !desktopSettings.busy; onTextEdited: desktopSettings.setColor(modelData, text); Accessible.name: modelData; Material.roundedScale: theme.radius }
                                }
                            }
                            Button { text: qsTr("Save as new theme…"); enabled: !desktopSettings.busy; onClicked: naming.open(); Material.roundedScale: theme.radius }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                            Label { text: qsTr("Desktop preview"); font.bold: true }
                            Rectangle {
                                Layout.fillWidth: true; Layout.fillHeight: true
                                color: win.previewColor("darker_background", theme.background)
                                radius: theme.radius
                                ColumnLayout {
                                    anchors.fill: parent; anchors.margins: 18; spacing: 18
                                    Rectangle {
                                        Layout.fillWidth: true; Layout.preferredHeight: 38; color: win.previewColor("background", theme.background)
                                        Label { anchors.centerIn: parent; text: "◈    Westfarthing    •    12:00"; color: win.previewColor("foreground", theme.foreground) }
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true; Layout.fillHeight: true; color: win.previewColor("background", theme.background)
                                        border.width: 2; border.color: win.previewColor("accent", theme.accent); radius: theme.radius
                                        ColumnLayout {
                                            anchors.fill: parent; anchors.margins: 20
                                            Label { text: qsTr("Your desktop, your colors"); font.pixelSize: 22; font.bold: true; color: win.previewColor("foreground", theme.foreground); Layout.fillWidth: true; wrapMode: Text.Wrap }
                                            Label { text: qsTr("A sample window and terminal. Application-specific theme overrides are not copied."); color: win.previewColor("foreground", theme.foreground); Layout.fillWidth: true; wrapMode: Text.Wrap }
                                            Rectangle {
                                                Layout.fillWidth: true; Layout.preferredHeight: 70; color: win.previewColor("darker_background", theme.background)
                                                Label { anchors.fill: parent; anchors.margins: 12; text: "$ echo Westfarthing\nWestfarthing"; font.family: "monospace"; color: win.previewColor("green", theme.foreground) }
                                            }
                                            RowLayout {
                                                Repeater { model: ["red", "yellow", "green", "cyan", "blue", "magenta"]; Rectangle { required property string modelData; Layout.fillWidth: true; Layout.preferredHeight: 28; color: win.previewColor(modelData, theme.foreground) } }
                                            }
                                            Item { Layout.fillHeight: true }
                                        }
                                    }
                                }
                            }
                            Label { text: qsTr("This preview does not change the live desktop."); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.8 }
                        }
                    }
                }
                Item {
                    ScrollView {
                        anchors.fill: parent; contentWidth: availableWidth; clip: true
                        ColumnLayout {
                            width: parent.width; spacing: 14
                            Label { text: qsTr("Desktop appearance"); font.pixelSize: 20; font.bold: true }
                            RowLayout {
                            Button { text: qsTr("Discard draft changes"); enabled: !desktopSettings.busy && desktopSettings.dirty; onClicked: { win.pendingTheme = desktopSettings.themeName; win.pendingProfile = ""; win.discardClose = false; discard.open() } Material.roundedScale: theme.radius }
                            Button { text: qsTr("Read current settings"); enabled: !desktopSettings.busy && !desktopSettings.dirty; onClicked: desktopSettings.refreshSettings(); Material.roundedScale: theme.radius }
                            }
                            Label { visible: !desktopSettings.settingsReady; text: qsTr("Read the current desktop settings to begin."); Layout.fillWidth: true; wrapMode: Text.Wrap }
                            GridLayout {
                                columns: 4; Layout.fillWidth: true; enabled: desktopSettings.settingsReady && !desktopSettings.busy
                                Label { text: qsTr("Monospace font") }
                                ComboBox { Layout.fillWidth: true; Layout.columnSpan: 3; model: desktopSettings.fonts; currentIndex: model.indexOf(desktopSettings.settings.font); onActivated: desktopSettings.setSetting("font", currentText); Material.roundedScale: theme.radius }
                                Label { text: qsTr("Text size") }
                                SpinBox { from: 9; to: 20; value: desktopSettings.settings.textSize || 12; onValueModified: desktopSettings.setSetting("textSize", value); Material.roundedScale: theme.radius }
                                Label { text: qsTr("Window corners") }
                                ComboBox { Layout.fillWidth: true; Layout.minimumWidth: 160; textRole: "label"; valueRole: "value"; model: [{label: qsTr("Follow theme"), value: "theme"}, {label: qsTr("Sharp"), value: "sharp"}, {label: qsTr("Rounded"), value: "rounded"}]; currentIndex: Math.max(0, model.findIndex(function(a) { return a.value === desktopSettings.settings.corners })); onActivated: desktopSettings.setSetting("corners", currentValue); Material.roundedScale: theme.radius }
                                Label { text: qsTr("Inner gaps") }
                                SpinBox { from: 0; to: 100; value: desktopSettings.settings.gapsIn || 0; onValueModified: desktopSettings.setSetting("gapsIn", value); Material.roundedScale: theme.radius }
                                Label { text: qsTr("Outer gaps") }
                                SpinBox { from: 0; to: 100; value: desktopSettings.settings.gapsOut || 0; onValueModified: desktopSettings.setSetting("gapsOut", value); Material.roundedScale: theme.radius }
                                Label { text: qsTr("Border width") }
                                SpinBox { from: 0; to: 10; value: desktopSettings.settings.borderWidth || 0; onValueModified: desktopSettings.setSetting("borderWidth", value); Material.roundedScale: theme.radius }
                                Label { text: qsTr("Remove gaps") }
                                CheckBox { checked: desktopSettings.settings.noGaps || false; onToggled: desktopSettings.setSetting("noGaps", checked) }
                                Label { text: qsTr("Bar position") }
                                ComboBox { Layout.fillWidth: true; Layout.minimumWidth: 160; textRole: "label"; valueRole: "value"; model: [{label: qsTr("Top"), value: "top"}, {label: qsTr("Bottom"), value: "bottom"}, {label: qsTr("Left"), value: "left"}, {label: qsTr("Right"), value: "right"}]; currentIndex: Math.max(0, model.findIndex(function(a) { return a.value === desktopSettings.settings.barPosition })); onActivated: desktopSettings.setSetting("barPosition", currentValue); Material.roundedScale: theme.radius }
                                Label { text: qsTr("Bar background") }
                                ComboBox { Layout.fillWidth: true; Layout.minimumWidth: 160; textRole: "label"; valueRole: "value"; model: [{label: qsTr("Opaque"), value: "opaque"}, {label: qsTr("Glassy"), value: "glassy"}, {label: qsTr("None"), value: "none"}]; currentIndex: Math.max(0, model.findIndex(function(a) { return a.value === desktopSettings.settings.barBackground })); onActivated: desktopSettings.setSetting("barBackground", currentValue); Material.roundedScale: theme.radius }
                            }
                            Label { text: qsTr("Gap and border controls require the standard Omarchy Lua configuration. Existing custom settings outside Bowerbird's section are preserved."); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.8 }
                        }
                    }
                }
                Item {
                    ColumnLayout {
                        anchors.fill: parent; spacing: 12
                        Label { text: qsTr("Default applications"); font.pixelSize: 20; font.bold: true }
                        Label { text: qsTr("Choose desktop defaults. Installing an application is a separate action and does not apply the profile."); Layout.fillWidth: true; wrapMode: Text.Wrap }
                        Button { text: qsTr("Refresh applications"); enabled: !desktopSettings.busy; onClicked: desktopSettings.refreshApps(); Material.roundedScale: theme.radius }
                        ScrollView {
                            Layout.fillWidth: true; Layout.fillHeight: true; contentWidth: availableWidth; clip: true
                            ScrollBar.vertical.policy: ScrollBar.AlwaysOn
                            ColumnLayout {
                                width: parent.width; spacing: 12
                                Repeater {
                                    model: [ {key: "fileManager", label: qsTr("Folder explorer")}, {key: "browser", label: qsTr("Web browser")}, {key: "terminal", label: qsTr("Terminal")}, {key: "editor", label: qsTr("Editor")}, {key: "pdf", label: qsTr("PDF documents")}, {key: "video", label: qsTr("MP4 video")}, {key: "image", label: qsTr("PNG images")} ]
                                    RowLayout {
                                        id: appRow
                                        required property var modelData
                                        Layout.fillWidth: true; enabled: desktopSettings.settingsReady && !desktopSettings.busy
                                        Label { text: appRow.modelData.label; Layout.preferredWidth: 180; wrapMode: Text.Wrap }
                                        ComboBox {
                                            id: appChoice; Layout.fillWidth: true
                                            model: desktopSettings.appChoices[appRow.modelData.key] || []
                                            textRole: "label"; valueRole: "id"
                                            currentIndex: { const selected = desktopSettings.settings[appRow.modelData.key]; for (let i = 0; i < model.length; i++) if (model[i].id === selected) return i; return -1 }
                                            onActivated: desktopSettings.setSetting(appRow.modelData.key, currentValue)
                                            Material.roundedScale: theme.radius
                                        }
                                        Label { text: appChoice.currentIndex >= 0 && appChoice.model[appChoice.currentIndex].installed ? qsTr("Installed") : qsTr("Not installed"); Layout.preferredWidth: 115; wrapMode: Text.Wrap }
                                        Button {
                                            text: qsTr("Install…")
                                            enabled: appChoice.currentIndex >= 0 && !appChoice.model[appChoice.currentIndex].installed && appChoice.model[appChoice.currentIndex].package.length > 0
                                            onClicked: { installDialog.role = appRow.modelData.key; installDialog.appId = appChoice.currentValue; installDialog.appLabel = appChoice.currentText; installDialog.open() }
                                            Material.roundedScale: theme.radius
                                        }
                                    }
                                }
                                CheckBox { text: qsTr("Use the folder explorer for Super+Shift+F"); checked: desktopSettings.settings.filesShortcut || false; enabled: desktopSettings.settingsReady && !desktopSettings.busy; onToggled: desktopSettings.setSetting("filesShortcut", checked) }
                                Label { text: qsTr("Folder defaults affect applications using inode/directory. File-selection dialogs are separate. Lynx keeps its Westfarthing-specific Strata provider."); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.8 }
                            }
                        }
                    }
                }
                Item {
                    ColumnLayout {
                        anchors.fill: parent; spacing: 12
                        Label { text: qsTr("Applications in the launcher"); font.pixelSize: 20; font.bold: true }
                        Label { text: qsTr("Show or hide entries without uninstalling applications. Review changes to apply visibility. Custom shortcuts are added immediately when saved."); Layout.fillWidth: true; wrapMode: Text.Wrap }
                        RowLayout {
                            TextField { id: appSearch; placeholderText: qsTr("Search applications…"); Layout.fillWidth: true; Material.roundedScale: theme.radius }
                            Button { text: qsTr("Refresh"); enabled: !desktopSettings.busy; onClicked: desktopSettings.refreshApps(); Material.roundedScale: theme.radius }
                            Button { text: qsTr("Add shortcut…"); enabled: !desktopSettings.busy; onClicked: newLauncher.open(); Material.roundedScale: theme.radius }
                        }
                        ListView {
                            Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 4
                            model: desktopSettings.launchers.filter(function(a) { return (a.name + " " + a.id).toLowerCase().indexOf(appSearch.text.toLowerCase()) >= 0 })
                            ScrollBar.vertical: ScrollBar {}
                            delegate: ItemDelegate {
                                required property var modelData
                                width: ListView.view.width; height: 70
                                contentItem: RowLayout {
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Label { text: modelData.name; Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText }
                                        Label { text: modelData.id + (modelData.restricted ? qsTr(" — desktop-restricted") : ""); opacity: 0.65; Layout.fillWidth: true; elide: Text.ElideRight; textFormat: Text.PlainText }
                                    }
                                    CheckBox { text: modelData.protected ? qsTr("Internal entry") : qsTr("Show"); checked: modelData.protected ? modelData.shown : (desktopSettings.visibility[modelData.id] || false); enabled: !modelData.protected && !desktopSettings.busy; onToggled: desktopSettings.setLauncherVisible(modelData.id, checked) }
                                }
                            }
                        }
                        Label { text: qsTr("Desktop restrictions and missing executables may still keep an entry out of the app list. Westfarthing's internal launcher entries stay hidden."); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.8 }
                    }
                }
                Item {
                    ColumnLayout {
                        anchors.fill: parent; spacing: 16
                        Label { text: qsTr("Configuration profiles"); font.pixelSize: 20; font.bold: true }
                        Label { text: qsTr("Save a palette, desktop settings, default apps, and launcher visibility together. Loading prepares a draft; nothing changes until you review and apply it."); Layout.fillWidth: true; wrapMode: Text.Wrap }
                        RowLayout {
                            Button { text: qsTr("Save profile…"); enabled: !desktopSettings.busy && desktopSettings.settingsReady; onClicked: { profileNaming.duplicate = false; profileNaming.open() } Material.roundedScale: theme.radius }
                            Button { text: qsTr("Import…"); enabled: !desktopSettings.busy; onClicked: settingsImportPicker.openFile(); Material.roundedScale: theme.radius }
                            Button { text: qsTr("Refresh"); enabled: !desktopSettings.busy; onClicked: desktopSettings.refreshProfiles(); Material.roundedScale: theme.radius }
                        }
                        ListView {
                            id: profiles; Layout.fillWidth: true; Layout.fillHeight: true; clip: true; model: desktopSettings.profiles
                            ScrollBar.vertical: ScrollBar {}
                            delegate: ItemDelegate { required property string modelData; required property int index; width: ListView.view.width; text: modelData; highlighted: ListView.isCurrentItem; onClicked: profiles.currentIndex = index; onDoubleClicked: win.loadProfile(modelData) }
                            Label { anchors.centerIn: parent; visible: profiles.count === 0; text: qsTr("No saved profiles yet.") }
                        }
                        Flow {
                            Layout.fillWidth: true; spacing: 8; enabled: !desktopSettings.busy && profiles.currentIndex >= 0
                            Button { text: qsTr("Load profile"); onClicked: win.loadProfile(desktopSettings.profiles[profiles.currentIndex]); Material.roundedScale: theme.radius }
                            Button { text: qsTr("Duplicate…"); onClicked: { profileNaming.duplicate = true; profileNaming.source = desktopSettings.profiles[profiles.currentIndex]; profileNaming.open() } Material.roundedScale: theme.radius }
                            Button { text: qsTr("Export…"); onClicked: { win.exportName = desktopSettings.profiles[profiles.currentIndex]; settingsExportPicker.openDirectory() } Material.roundedScale: theme.radius }
                            Button { text: qsTr("Delete profile…"); onClicked: { deleteProfile.profileName = desktopSettings.profiles[profiles.currentIndex]; deleteProfile.open() } Material.roundedScale: theme.radius }
                        }
                        Label { text: qsTr("Profiles do not bundle wallpapers, applications, or custom shortcut commands. Missing applications and shortcuts must be available before applying."); Layout.fillWidth: true; wrapMode: Text.Wrap; opacity: 0.8 }
                    }
                }
            }
            Label { text: desktopSettings.message; visible: text.length > 0; Layout.fillWidth: true; wrapMode: Text.Wrap; textFormat: Text.PlainText }
            RowLayout {
                Button { objectName: "restoreSettings"; text: qsTr("Restore previous…"); enabled: !desktopSettings.busy && desktopSettings.canRestore; onClicked: win.review(true); Material.roundedScale: theme.radius }
                Item { Layout.fillWidth: true }
                Button { objectName: "reviewSettings"; text: qsTr("Review changes…"); enabled: !desktopSettings.busy; onClicked: win.review(false); Material.roundedScale: theme.radius }
            }
        }
    }
    Dialog {
        id: profileNaming; property bool duplicate: false; property string source: ""
        title: duplicate ? qsTr("Duplicate profile") : qsTr("Save profile"); modal: true; anchors.centerIn: parent; width: Math.min(500, win.width - 60)
        standardButtons: Dialog.Save | Dialog.Cancel
        background: Rectangle { color: theme.background; radius: theme.radius; border.color: theme.accent }
        contentItem: TextField { id: profileNameField; placeholderText: qsTr("Name, e.g. focused-work"); maximumLength: 64; Material.roundedScale: theme.radius; LayoutMirroring.enabled: win.rightToLeft }
        onOpened: profileNameField.forceActiveFocus()
        onAccepted: { if (duplicate) desktopSettings.duplicateProfile(source, profileNameField.text); else desktopSettings.saveProfile(profileNameField.text) }
    }
    Dialog {
        id: deleteProfile; property string profileName
        title: qsTr("Delete profile %1?").arg(profileName); modal: true; anchors.centerIn: parent
        standardButtons: Dialog.Ok | Dialog.Cancel
        background: Rectangle { color: theme.background; radius: theme.radius; border.color: theme.accent }
        onAccepted: desktopSettings.removeProfile(profileName)
    }
    Dialog {
        id: newLauncher; title: qsTr("Add an application shortcut"); modal: true; anchors.centerIn: parent; width: Math.min(680, win.width - 60)
        standardButtons: Dialog.Save | Dialog.Cancel
        background: Rectangle { color: theme.background; radius: theme.radius; border.color: theme.accent }
        contentItem: ColumnLayout {
            LayoutMirroring.enabled: win.rightToLeft; LayoutMirroring.childrenInherit: true
            TextField { id: launcherName; placeholderText: qsTr("Shortcut name"); Layout.fillWidth: true; Material.roundedScale: theme.radius }
            TextField { id: launcherProgram; placeholderText: qsTr("Executable name or absolute path"); Layout.fillWidth: true; Material.roundedScale: theme.radius }
            TextField { id: launcherArgs; placeholderText: qsTr("Arguments (optional, double-quote spaces)"); Layout.fillWidth: true; Material.roundedScale: theme.radius }
            CheckBox { id: launcherTerminal; text: qsTr("Run in a terminal") }
            Label { text: qsTr("This creates a shortcut; it does not run the command. Use the application list to hide it later."); Layout.fillWidth: true; wrapMode: Text.Wrap }
        }
        onAccepted: desktopSettings.addLauncher(launcherName.text, launcherProgram.text, launcherArgs.text, launcherTerminal.checked)
    }
    Dialog {
        id: installDialog; property string role; property string appId; property string appLabel
        title: qsTr("Install %1?").arg(appLabel); modal: true; anchors.centerIn: parent; width: Math.min(600, win.width - 60)
        standardButtons: Dialog.Ok | Dialog.Cancel
        background: Rectangle { color: theme.background; radius: theme.radius; border.color: theme.accent }
        contentItem: Label { text: qsTr("A terminal will open the package manager. Review any authentication prompt there. Close the terminal when finished, then refresh the application list."); wrapMode: Text.Wrap; LayoutMirroring.enabled: win.rightToLeft }
        onAccepted: desktopSettings.installApp(role, appId)
    }
    Dialog {
        id: naming; title: qsTr("Save a new theme"); modal: true; anchors.centerIn: parent; width: Math.min(480, win.width - 60)
        standardButtons: Dialog.Save | Dialog.Cancel
        background: Rectangle { color: theme.background; radius: theme.radius; border.color: theme.accent }
        contentItem: TextField { id: themeName; placeholderText: qsTr("Name, e.g. evening-blue"); maximumLength: 48; Material.roundedScale: theme.radius; LayoutMirroring.enabled: win.rightToLeft }
        onOpened: themeName.forceActiveFocus()
        onAccepted: desktopSettings.saveTheme(themeName.text)
    }
    Dialog {
        id: confirmation; objectName: "settingsConfirmation"; title: win.restoring ? qsTr("Restore desktop settings?") : qsTr("Apply desktop settings?")
        modal: true; anchors.centerIn: parent; width: Math.min(720, win.width - 60)
        standardButtons: Dialog.Ok | Dialog.Cancel
        background: Rectangle { color: theme.background; radius: theme.radius; border.color: theme.accent }
        contentItem: ScrollView {
            implicitWidth: 620; implicitHeight: 360; contentWidth: availableWidth; clip: true
            LayoutMirroring.enabled: win.rightToLeft; LayoutMirroring.childrenInherit: true
            Label { width: parent.width; text: desktopSettings.review.join("\n") + "\n\n" + qsTr("Applications may refresh or need reopening. A restore point is saved before changes."); wrapMode: Text.Wrap; textFormat: Text.PlainText }
        }
        onAccepted: { if (win.restoring) desktopSettings.restore(); else desktopSettings.apply() }
        onRejected: desktopSettings.clearReview()
    }
    Dialog {
        id: discard; title: qsTr("Discard unsaved edits?"); modal: true; anchors.centerIn: parent
        standardButtons: Dialog.Discard | Dialog.Cancel
        background: Rectangle { color: theme.background; radius: theme.radius; border.color: theme.accent }
        onDiscarded: { if (win.discardClose) { win.allowClose = true; win.close() } else { desktopSettings.discardEdits(); if (win.pendingProfile.length > 0) desktopSettings.loadProfile(win.pendingProfile); else desktopSettings.loadTheme(win.pendingTheme) } }
    }
    Dialog {
        id: help; title: qsTr("Bowerbird help"); modal: true; anchors.centerIn: parent; width: Math.min(640, win.width - 60)
        standardButtons: Dialog.Close
        background: Rectangle { color: theme.background; radius: theme.radius; border.color: theme.accent }
        contentItem: Label { text: qsTr("Load a theme, edit its colors, then save a new copy. Review changes before applying. Restore returns to the previous selection. Ctrl+S saves a theme; Ctrl+W closes; F1 opens help."); wrapMode: Text.Wrap; LayoutMirroring.enabled: win.rightToLeft }
    }
}
