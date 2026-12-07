import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1180; height: 820; minimumWidth: 940; minimumHeight: 680
    visible: true; title: qsTr("Squirrel — Workspaces"); color: theme.background
    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent; Material.background: theme.background; Material.foreground: theme.foreground
    Material.roundedScale: theme.radius
    property bool allowClose: false
    property string pendingLoad: ""
    property string discardAction: ""
    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.enabled: rtl; LayoutMirroring.childrenInherit: true
    onClosing: function(event) { if (workspaceProfiles.busy) event.accepted = false; else if ((workspaceProfiles.dirty || workspaceProfiles.pending) && !allowClose) { event.accepted = false; win.discardAction = "close"; discard.open() } }
    component PlainLabel: Label { color: theme.foreground; textFormat: Text.PlainText; wrapMode: Text.WordWrap }
    component ActionButton: Button { id: action; contentItem: Label { text: action.text; textFormat: Text.PlainText; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; color: theme.foreground; opacity: action.enabled ? 1 : 0.4 } }
    component PanelDialog: Dialog {
        id: panel; anchors.centerIn: Overlay.overlay; width: Math.min(820, win.width - 48); modal: true; focus: true
        background: Rectangle { color: theme.background; border.color: theme.accent; radius: theme.radius }
        footer: DialogButtonBox { standardButtons: panel.standardButtons; onAccepted: panel.accept(); onRejected: panel.reject(); LayoutMirroring.enabled: win.rtl; LayoutMirroring.childrenInherit: true }
    }
    function requestReplace(action) { win.discardAction = action; if (workspaceProfiles.dirty || workspaceProfiles.pending) discard.open(); else win.replaceDraft() }
    function replaceDraft() { if (win.discardAction === "new") workspaceProfiles.newProfile(); else if (win.discardAction === "load") workspaceProfiles.load(win.pendingLoad); else { win.allowClose = true; win.close() } }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 24; spacing: 12
        RowLayout {
            PlainLabel { Layout.fillWidth: true; text: win.title; font.bold: true; font.pixelSize: 24 }
            ActionButton { text: qsTr("Refresh"); enabled: !workspaceProfiles.busy; onClicked: workspaceProfiles.refresh() }
            ActionButton { text: qsTr("Help"); onClicked: help.open() }
        }
        PlainLabel { Layout.fillWidth: true; text: qsTr("Save app groups. Review launches first, then review the actual windows before moving them to workspaces.") }
        RowLayout {
            ComboBox { id: savedProfiles; Layout.fillWidth: true; model: workspaceProfiles.profiles; textRole: "name"; valueRole: "file"; enabled: !workspaceProfiles.busy }
            ActionButton { text: qsTr("Load profile"); enabled: savedProfiles.currentIndex >= 0 && !workspaceProfiles.busy; onClicked: { win.pendingLoad = savedProfiles.currentValue; win.requestReplace("load") } }
            ActionButton { text: qsTr("New profile"); enabled: !workspaceProfiles.busy; onClicked: win.requestReplace("new") }
        }
        RowLayout {
            TextField { id: profileName; objectName: "workspaceName"; Layout.fillWidth: true; text: workspaceProfiles.name; placeholderText: qsTr("Profile name"); maximumLength: 80; enabled: !workspaceProfiles.busy; onTextEdited: workspaceProfiles.setName(text) }
            ActionButton { text: qsTr("Save new copy"); enabled: !workspaceProfiles.busy; onClicked: workspaceProfiles.save() }
        }
        RowLayout {
            ComboBox { id: apps; Layout.fillWidth: true; model: workspaceProfiles.catalog; textRole: "name"; valueRole: "id"; enabled: !workspaceProfiles.busy && !workspaceProfiles.pending }
            ActionButton { text: qsTr("Add application"); enabled: apps.enabled && apps.currentIndex >= 0; onClicked: workspaceProfiles.addEntry(apps.currentValue) }
        }
        ScrollView {
            id: scroller; Layout.fillWidth: true; Layout.fillHeight: true; clip: true; contentWidth: availableWidth
            ColumnLayout {
                width: scroller.availableWidth; spacing: 12
                Repeater {
                    model: workspaceProfiles.entries
                    delegate: Frame {
                        id: entry; required property var modelData; required property int index; Layout.fillWidth: true
                        ColumnLayout {
                            anchors.fill: parent
                            RowLayout {
                                PlainLabel { Layout.fillWidth: true; text: entry.modelData.desktop; font.bold: true }
                                ActionButton { text: qsTr("Remove"); enabled: !workspaceProfiles.busy && !workspaceProfiles.pending; onClicked: workspaceProfiles.removeEntry(entry.index) }
                            }
                            RowLayout {
                                TextField { Layout.fillWidth: true; text: entry.modelData.class; placeholderText: qsTr("Exact initial window class (optional)"); maximumLength: 256; enabled: !workspaceProfiles.busy && !workspaceProfiles.pending; onEditingFinished: workspaceProfiles.setEntry(entry.index, "class", text) }
                                ComboBox { Layout.preferredWidth: 210; model: workspaceProfiles.windowClasses; currentIndex: -1; displayText: qsTr("Use an open app class"); enabled: !workspaceProfiles.busy && !workspaceProfiles.pending; onActivated: workspaceProfiles.setEntry(entry.index, "class", currentText) }
                                ComboBox {
                                    id: targetPicker; Layout.fillWidth: true
                                    model: [{key: "", label: qsTr("Launch or reuse without moving")}].concat(workspaceProfiles.targets)
                                    textRole: "label"; valueRole: "key"
                                    currentIndex: { for (let i=0; i<model.length; ++i) if (model[i].key === entry.modelData.target) return i; return -1 }
                                    displayText: currentIndex >= 0 ? currentText : qsTr("Saved monitor is disconnected")
                                    enabled: !workspaceProfiles.busy && !workspaceProfiles.pending
                                    onActivated: workspaceProfiles.setEntry(entry.index, "target", currentValue)
                                }
                            }
                        }
                    }
                }
                PlainLabel { Layout.fillWidth: true; visible: workspaceProfiles.entries.length === 0; text: qsTr("Add installed applications above. Bowerbird can create a custom launcher with explicit arguments when needed.") }
            }
        }
        ScrollView { Layout.fillWidth: true; Layout.preferredHeight: Math.min(message.implicitHeight + 8, 100); visible: message.text.length > 0; clip: true; contentWidth: availableWidth
            TextArea { id: message; text: workspaceProfiles.message; readOnly: true; textFormat: TextEdit.PlainText; wrapMode: TextEdit.Wrap; color: theme.foreground; background: null }
        }
        PlainLabel { Layout.fillWidth: true; text: workspaceProfiles.pending ? qsTr("Placement is pending. Apps stay open if you finish or cancel this session.") : qsTr("Matching uses the exact initial window class. An existing window is reused; the review identifies it by title and address.") }
        RowLayout {
            BusyIndicator { running: workspaceProfiles.busy; visible: running; Layout.preferredWidth: 32; Layout.preferredHeight: 32 }
            ActionButton { text: qsTr("Cancel operation"); visible: workspaceProfiles.busy; onClicked: workspaceProfiles.cancel() }
            Item { Layout.fillWidth: true }
            ActionButton { text: qsTr("Finish session"); visible: workspaceProfiles.pending; enabled: !workspaceProfiles.busy; onClicked: workspaceProfiles.finishSession() }
            ActionButton { objectName: "workspaceReview"; text: workspaceProfiles.pending ? qsTr("Review placement") : qsTr("Review launches"); enabled: !workspaceProfiles.busy && workspaceProfiles.entries.length > 0; onClicked: workspaceProfiles.pending ? workspaceProfiles.previewPlacement() : workspaceProfiles.previewLaunch() }
        }
    }
    Connections { target: workspaceProfiles; function onReviewReady() { reviewDialog.open() } }
    PanelDialog {
        id: reviewDialog; objectName: "workspaceReviewDialog"; title: workspaceProfiles.reviewKind === "placement" ? qsTr("Move these windows?") : qsTr("Launch or reuse these apps?"); standardButtons: Dialog.Ok | Dialog.Cancel
        contentItem: ColumnLayout {
            LayoutMirroring.enabled: win.rtl; LayoutMirroring.childrenInherit: true
            PlainLabel { Layout.fillWidth: true; text: qsTr("Actions run in order. Cancellation or failure leaves earlier launches and moves in place. No applications are closed.") }
            ScrollView { Layout.fillWidth: true; Layout.preferredHeight: 300; clip: true; contentWidth: availableWidth; TextArea { text: workspaceProfiles.review; textFormat: TextEdit.PlainText; wrapMode: TextEdit.Wrap; readOnly: true; color: theme.foreground } }
        }
        onAccepted: workspaceProfiles.confirm()
    }
    PanelDialog { id: discard; title: qsTr("Discard draft or pending placement?"); standardButtons: Dialog.Ok | Dialog.Cancel; contentItem: PlainLabel { text: qsTr("Unsaved profile edits and pending window choices will be discarded. Already opened apps stay open.") } onAccepted: win.replaceDraft() }
    PanelDialog { id: help; title: qsTr("Squirrel shortcuts"); standardButtons: Dialog.Close; contentItem: PlainLabel { text: qsTr("Ctrl+S: save a new profile copy\nCtrl+R: refresh apps and monitors\nCtrl+Return: review launches or placement\nCtrl+W / Ctrl+Q: close\nF1 / Ctrl+?: help\n\nWindow class comes from StartupWMClass when available. Enter the exact initialClass shown by hyprctl clients -j if needed. Empty class means launch without matching. Profiles use Omarchy's monitor identities and ten workspace slots. New windows require a separate placement review; slow apps can be reviewed again later. Pinned or grouped windows must be unpinned or ungrouped first. Window sizes, documents and terminal sessions are not captured."); LayoutMirroring.enabled: win.rtl } }
    Shortcut { sequence: "Ctrl+S"; enabled: !workspaceProfiles.busy; onActivated: workspaceProfiles.save() }
    Shortcut { sequence: "Ctrl+R"; enabled: !workspaceProfiles.busy; onActivated: workspaceProfiles.refresh() }
    Shortcut { sequence: "Ctrl+Return"; enabled: !workspaceProfiles.busy; onActivated: workspaceProfiles.pending ? workspaceProfiles.previewPlacement() : workspaceProfiles.previewLaunch() }
    Shortcut { sequence: "Ctrl+W"; onActivated: win.close() }
    Shortcut { sequence: "Ctrl+Q"; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.open() }
    Shortcut { sequence: "Ctrl+?"; onActivated: help.open() }
    Component.onCompleted: workspaceProfiles.refresh()
}
