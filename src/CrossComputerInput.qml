import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

ApplicationWindow {
    id: win
    width: 1120
    height: 780
    minimumWidth: 800
    minimumHeight: 580
    visible: true
    title: qsTr("Albatross — Cross-Computer Input")
    color: theme.background

    Material.theme: theme.light ? Material.Light : Material.Dark
    Material.accent: theme.accent
    Material.background: theme.background
    Material.foreground: theme.foreground

    readonly property bool rtl: Qt.application.layoutDirection === Qt.RightToLeft
    property bool allowClose: false
    property string pendingAction: ""
    property int inspectorTab: 0

    LayoutMirroring.enabled: rtl
    LayoutMirroring.childrenInherit: true

    function reviewStart() {
        if (crossComputerInput.previewStart())
            startConfirm.open()
    }

    function request(action) {
        if (crossComputerInput.dirty) {
            pendingAction = action
            discardDialog.open()
        } else {
            proceed(action)
        }
    }

    function proceed(action) {
        if (action === "close") {
            allowClose = true
            crossComputerInput.stopSession()
            win.close()
        } else if (action === "reload") {
            crossComputerInput.reload()
        }
    }

    Connections {
        target: crossComputerInput
        function onSessionChanged() {
            if (crossComputerInput.running)
                win.inspectorTab = 1
        }
    }

    onClosing: function(event) {
        if (crossComputerInput.dirty && !win.allowClose) {
            event.accepted = false
            win.request("close")
            return
        }
        crossComputerInput.stopSession()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        WfTopBar {
            iconName: "swap"
            title: qsTr("Albatross")

            WfButton {
                objectName: "addPeerButton"
                iconName: "plus"
                compact: true
                text: qsTr("Add peer")
                shortcutHint: "Ctrl+N"
                enabled: crossComputerInput.peers.length < 4 && !crossComputerInput.running && !crossComputerInput.starting
                onClicked: crossComputerInput.addPeer()
            }

            WfButton {
                objectName: "saveInputShareButton"
                iconName: "save"
                compact: true
                primary: crossComputerInput.dirty && !crossComputerInput.running
                text: qsTr("Save profile")
                shortcutHint: "Ctrl+S"
                enabled: crossComputerInput.dirty
                onClicked: crossComputerInput.save()
            }

            Item { Layout.fillWidth: true }

            WfButton {
                objectName: "reconnectInputShareButton"
                iconName: "refresh"
                compact: true
                visible: crossComputerInput.running
                text: qsTr("Reconnect")
                onClicked: crossComputerInput.reconnectSession()
            }

            WfButton {
                objectName: "stopInputShareButton"
                iconName: "stop"
                compact: true
                danger: true
                visible: crossComputerInput.running || crossComputerInput.starting
                text: qsTr("Disconnect")
                onClicked: crossComputerInput.stopSession()
            }

            WfButton {
                objectName: "startInputShareButton"
                iconName: "play"
                compact: true
                primary: true
                visible: !crossComputerInput.running && !crossComputerInput.starting
                text: qsTr("Review & start")
                shortcutHint: "Ctrl+Enter"
                onClicked: win.reviewStart()
            }

            WfButton {
                objectName: "refreshInputShareButton"
                iconName: "refresh"
                subtle: true
                compact: true
                tooltipText: qsTr("Refresh")
                shortcutHint: "Ctrl+R"
                onClicked: crossComputerInput.refreshEnvironment()
            }

            WfButton {
                objectName: "inputShareHelpButton"
                iconName: "help"
                subtle: true
                compact: true
                tooltipText: qsTr("Keyboard shortcuts")
                shortcutHint: "F1"
                onClicked: help.opened ? help.close() : help.open()
            }
        }

        WfStageBackdrop {
            Layout.fillWidth: true
            Layout.fillHeight: true

            RowLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 14

                // Left pane: Local listener settings & directional LAN peers.
                ScrollView {
                    id: leftScroll
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contentWidth: availableWidth
                    clip: true

                    ColumnLayout {
                        width: leftScroll.availableWidth
                        spacing: 12

                        WfCard {
                            Layout.fillWidth: true
                            implicitHeight: listenerCol.implicitHeight + 28
                            color: theme.background
                            accented: crossComputerInput.running

                            ColumnLayout {
                                id: listenerCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 10

                                Label {
                                    text: qsTr("Local Listener & Safety")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                }

                                Label {
                                    Layout.fillWidth: true
                                    text: qsTr("Supervises lan-mouse over encrypted DTLS UDP. Nothing listens on the network until you start a session, and disconnecting or closing Albatross stops the daemon.")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    color: theme.foreground
                                    opacity: 0.65
                                    wrapMode: Text.Wrap
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10

                                    Label {
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: 1
                                        text: qsTr("Local UDP listen port")
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        color: theme.foreground
                                        wrapMode: Text.Wrap
                                    }

                                    WfSpinBox {
                                        id: listenPortSpin
                                        objectName: "listenPortSpin"
                                        from: 1024
                                        to: 65535
                                        enabled: !crossComputerInput.running && !crossComputerInput.starting
                                        value: crossComputerInput.listenPort
                                        onValueModified: crossComputerInput.listenPort = value
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10

                                    Label {
                                        Layout.fillWidth: true
                                        Layout.preferredWidth: 1
                                        text: qsTr("Emergency cursor release chord")
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        color: theme.foreground
                                        wrapMode: Text.WordWrap
                                    }

                                    WfComboBox {
                                        id: releasePresetCombo
                                        objectName: "releasePresetCombo"
                                        Layout.preferredWidth: 212
                                        enabled: !crossComputerInput.running && !crossComputerInput.starting
                                        model: [
                                            "A + S + D + F",
                                            "Left Ctrl + Left Shift + Esc",
                                            "Right Ctrl + Right Shift + Q"
                                        ]
                                        currentIndex: crossComputerInput.releasePreset
                                        onActivated: crossComputerInput.releasePreset = currentIndex
                                    }
                                }

                                CheckBox {
                                    id: unverifiedPairingCheck
                                    objectName: "unverifiedPairingCheck"
                                    Layout.fillWidth: true
                                    text: qsTr("Temporary pairing discovery (session-only — connect once to capture peer SHA-256 fingerprint)")
                                    enabled: !crossComputerInput.running && !crossComputerInput.starting
                                    checked: crossComputerInput.allowUnverifiedPairing
                                    contentItem: Label {
                                        text: unverifiedPairingCheck.text
                                        textFormat: Text.PlainText
                                        font.pixelSize: 12
                                        wrapMode: Text.Wrap
                                        color: theme.foreground
                                        opacity: unverifiedPairingCheck.enabled ? 0.9 : 0.45
                                        leftPadding: win.rtl ? 0 : unverifiedPairingCheck.indicator.width + unverifiedPairingCheck.spacing
                                        rightPadding: win.rtl ? unverifiedPairingCheck.indicator.width + unverifiedPairingCheck.spacing : 0
                                        verticalAlignment: Text.AlignVCenter
                                    }
                                    onToggled: crossComputerInput.allowUnverifiedPairing = checked
                                }
                            }
                        }

                        WfCard {
                            objectName: "emptyPeersCard"
                            visible: crossComputerInput.peers.length === 0
                            Layout.fillWidth: true
                            implicitHeight: emptyCol.implicitHeight + 44
                            color: theme.background

                            ColumnLayout {
                                id: emptyCol
                                anchors.centerIn: parent
                                width: Math.min(440, parent.width - 36)
                                spacing: 10

                                Rectangle {
                                    Layout.alignment: Qt.AlignHCenter
                                    Layout.preferredWidth: 44
                                    Layout.preferredHeight: 44
                                    radius: Math.min(6, theme.radius)
                                    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.14)
                                    border.width: 1
                                    border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.35)

                                    WfIcon {
                                        anchors.centerIn: parent
                                        name: "swap"
                                        size: 20
                                        color: theme.accent
                                    }
                                }

                                Label {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    text: qsTr("No peer computers configured")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 15
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                }

                                Label {
                                    Layout.fillWidth: true
                                    horizontalAlignment: Text.AlignHCenter
                                    text: qsTr("Add up to four LAN computers on your left, right, top, or bottom screen edge, and pin each peer's SHA-256 DTLS certificate fingerprint.")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 12
                                    color: theme.foreground
                                    opacity: 0.65
                                    wrapMode: Text.Wrap
                                }

                                WfButton {
                                    objectName: "emptyAddPeerButton"
                                    Layout.alignment: Qt.AlignHCenter
                                    iconName: "plus"
                                    primary: true
                                    text: qsTr("Add peer")
                                    onClicked: crossComputerInput.addPeer()
                                }
                            }
                        }

                        Repeater {
                            model: crossComputerInput.peers.length

                            WfCard {
                                id: peerCard
                                required property int index
                                readonly property var peer: crossComputerInput.peers[peerCard.index] || ({})
                                readonly property var edgeKeys: ["left", "right", "top", "bottom"]
                                readonly property bool editable: !crossComputerInput.running && !crossComputerInput.starting

                                objectName: "peerCard_" + peerCard.index
                                Layout.fillWidth: true
                                implicitHeight: peerCol.implicitHeight + 28
                                color: theme.background

                                ColumnLayout {
                                    id: peerCol
                                    anchors.fill: parent
                                    anchors.margins: 14
                                    spacing: 8

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 8

                                        CheckBox {
                                            id: peerEnabledCheck
                                            objectName: "peerEnabled_" + peerCard.index
                                            enabled: peerCard.editable
                                            checked: peerCard.peer.enabled !== undefined ? Boolean(peerCard.peer.enabled) : true
                                            text: qsTr("Active")
                                            contentItem: Label {
                                                text: peerEnabledCheck.text
                                                textFormat: Text.PlainText
                                                font.pixelSize: 12
                                                font.weight: Font.DemiBold
                                                color: theme.foreground
                                                opacity: peerEnabledCheck.enabled ? 0.9 : 0.45
                                                leftPadding: win.rtl ? 0 : peerEnabledCheck.indicator.width + peerEnabledCheck.spacing
                                                rightPadding: win.rtl ? peerEnabledCheck.indicator.width + peerEnabledCheck.spacing : 0
                                                verticalAlignment: Text.AlignVCenter
                                            }
                                            onToggled: crossComputerInput.setPeerField(peerCard.index, "enabled", checked)
                                        }

                                        WfTextField {
                                            id: peerNameField
                                            objectName: "peerName_" + peerCard.index
                                            Layout.fillWidth: true
                                            enabled: peerCard.editable
                                            placeholderText: qsTr("Peer label (e.g. Studio Laptop)")
                                            onTextEdited: crossComputerInput.setPeerField(peerCard.index, "name", text)
                                            Binding {
                                                target: peerNameField
                                                property: "text"
                                                value: peerCard.peer.name || ""
                                                when: !peerNameField.activeFocus
                                            }
                                        }

                                        WfComboBox {
                                            id: peerEdgeCombo
                                            objectName: "peerPosition_" + peerCard.index
                                            Layout.preferredWidth: 126
                                            enabled: peerCard.editable
                                            model: [
                                                qsTr("Left edge"),
                                                qsTr("Right edge"),
                                                qsTr("Top edge"),
                                                qsTr("Bottom edge")
                                            ]
                                            currentIndex: Math.max(0, peerCard.edgeKeys.indexOf(peerCard.peer.position || "right"))
                                            onActivated: crossComputerInput.setPeerField(peerCard.index, "position", peerCard.edgeKeys[currentIndex])
                                        }

                                        WfButton {
                                            objectName: "removePeer_" + peerCard.index
                                            iconName: "trash"
                                            subtle: true
                                            compact: true
                                            danger: true
                                            enabled: peerCard.editable
                                            tooltipText: qsTr("Remove peer")
                                            onClicked: crossComputerInput.removePeer(peerCard.index)
                                        }
                                    }

                                    RowLayout {
                                        Layout.fillWidth: true
                                        spacing: 8

                                        WfTextField {
                                            id: peerHostField
                                            objectName: "peerHost_" + peerCard.index
                                            Layout.fillWidth: true
                                            enabled: peerCard.editable
                                            placeholderText: qsTr("Hostname or IP (e.g. workstation.local or 192.168.1.24)")
                                            onTextEdited: crossComputerInput.setPeerField(peerCard.index, "hostname", text)
                                            Binding {
                                                target: peerHostField
                                                property: "text"
                                                value: peerCard.peer.hostname || ""
                                                when: !peerHostField.activeFocus
                                            }
                                        }

                                        WfSpinBox {
                                            id: peerPortSpin
                                            objectName: "peerPort_" + peerCard.index
                                            from: 1024
                                            to: 65535
                                            enabled: peerCard.editable
                                            value: peerCard.peer.port !== undefined ? peerCard.peer.port : 4242
                                            onValueModified: crossComputerInput.setPeerField(peerCard.index, "port", value)
                                        }
                                    }

                                    WfTextField {
                                        id: peerIpsField
                                        objectName: "peerIps_" + peerCard.index
                                        Layout.fillWidth: true
                                        enabled: peerCard.editable
                                        placeholderText: qsTr("Optional fallback IPs, comma-separated (e.g. 192.168.1.24, 10.0.0.24)")
                                        onTextEdited: crossComputerInput.setPeerField(peerCard.index, "ips", text)
                                        Binding {
                                            target: peerIpsField
                                            property: "text"
                                            value: peerCard.peer.ips || ""
                                            when: !peerIpsField.activeFocus
                                        }
                                    }

                                    WfTextField {
                                        id: peerFpField
                                        objectName: "peerFingerprint_" + peerCard.index
                                        Layout.fillWidth: true
                                        enabled: peerCard.editable
                                        font.family: "monospace"
                                        font.pixelSize: 12
                                        placeholderText: qsTr("Pinned SHA-256 DTLS fingerprint (64 hex digits)")
                                        onTextEdited: crossComputerInput.setPeerField(peerCard.index, "fingerprint", text)
                                        Binding {
                                            target: peerFpField
                                            property: "text"
                                            value: peerCard.peer.fingerprint || ""
                                            when: !peerFpField.activeFocus
                                        }
                                    }

                                    Flow {
                                        Layout.fillWidth: true
                                        spacing: 6
                                        visible: crossComputerInput.discoveredFingerprints.length > 0

                                        Repeater {
                                            model: crossComputerInput.discoveredFingerprints

                                            WfButton {
                                                id: pinBtn
                                                required property string modelData
                                                required property int index
                                                objectName: "pinDiscovered_" + peerCard.index + "_" + pinBtn.index
                                                iconName: "shield"
                                                compact: true
                                                text: qsTr("Pin %1…").arg(pinBtn.modelData.slice(0, 17))
                                                tooltipText: pinBtn.modelData
                                                onClicked: crossComputerInput.pinFingerprint(peerCard.index, pinBtn.modelData)
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Right pane: Wayland & provider readiness + TOML / Session log inspector.
                Item {
                    readonly property int targetWidth: Math.min(420, Math.max(300, Math.round(win.width * 0.37)))
                    Layout.preferredWidth: targetWidth
                    Layout.minimumWidth: 300
                    Layout.maximumWidth: 436
                    Layout.fillHeight: true

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 14

                        WfCard {
                            Layout.fillWidth: true
                            implicitHeight: diagCol.implicitHeight + 28
                            color: theme.background

                            ColumnLayout {
                                id: diagCol
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8

                                Label {
                                    text: qsTr("Wayland & Provider Readiness")
                                    textFormat: Text.PlainText
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    color: theme.foreground
                                }

                                Repeater {
                                    model: crossComputerInput.diagnostics

                                    WfCard {
                                        id: diagRow
                                        required property var modelData
                                        Layout.fillWidth: true
                                        implicitHeight: diagRowCol.implicitHeight + 16

                                        ColumnLayout {
                                            id: diagRowCol
                                            anchors.fill: parent
                                            anchors.margins: 8
                                            spacing: 3

                                            RowLayout {
                                                Layout.fillWidth: true
                                                spacing: 8

                                                Label {
                                                    Layout.fillWidth: true
                                                    Layout.preferredWidth: 1
                                                    textFormat: Text.PlainText
                                                    font.weight: Font.DemiBold
                                                    font.pixelSize: 12
                                                    color: theme.foreground
                                                    wrapMode: Text.WordWrap
                                                    text: diagRow.modelData.name
                                                }

                                                Label {
                                                    textFormat: Text.PlainText
                                                    font.pixelSize: 11
                                                    font.weight: Font.DemiBold
                                                    color: diagRow.modelData.status === "supported"
                                                        ? theme.accent
                                                        : (diagRow.modelData.status === "partial"
                                                           ? theme.foreground
                                                           : (theme.colors.red || "#ef4444"))
                                                    text: diagRow.modelData.statusLabel
                                                }
                                            }

                                            Label {
                                                Layout.fillWidth: true
                                                textFormat: Text.PlainText
                                                font.pixelSize: 11
                                                color: theme.foreground
                                                opacity: 0.68
                                                wrapMode: Text.Wrap
                                                text: diagRow.modelData.detail
                                            }
                                        }
                                    }
                                }
                            }
                        }

                        WfCard {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            color: theme.background

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 14
                                spacing: 8

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6

                                    WfToolGroup {
                                        WfButton {
                                            objectName: "tomlTabButton"
                                            compact: true
                                            subtle: true
                                            checked: win.inspectorTab === 0
                                            text: qsTr("Config TOML")
                                            onClicked: win.inspectorTab = 0
                                        }
                                        WfButton {
                                            objectName: "logTabButton"
                                            compact: true
                                            subtle: true
                                            checked: win.inspectorTab === 1
                                            text: qsTr("Session log")
                                            onClicked: win.inspectorTab = 1
                                        }
                                    }

                                    Item { Layout.fillWidth: true }

                                    WfButton {
                                        objectName: "clearLogButton"
                                        visible: win.inspectorTab === 1
                                        iconName: "clear"
                                        subtle: true
                                        compact: true
                                        enabled: crossComputerInput.logText.length > 0 || crossComputerInput.discoveredFingerprints.length > 0
                                        text: qsTr("Clear")
                                        onClicked: crossComputerInput.clearLogs()
                                    }
                                }

                                WfCard {
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    recessed: true

                                    ScrollView {
                                        anchors.fill: parent
                                        anchors.margins: 8
                                        contentWidth: availableWidth
                                        clip: true

                                        TextArea {
                                            objectName: win.inspectorTab === 0 ? "tomlPreviewArea" : "sessionLogArea"
                                            text: win.inspectorTab === 0
                                                ? crossComputerInput.tomlPreview
                                                : (crossComputerInput.logText.length > 0
                                                   ? crossComputerInput.logText
                                                   : qsTr("No active session output yet. Start a session to view lan-mouse connection events and discovered peer fingerprints."))
                                            textFormat: TextEdit.PlainText
                                            readOnly: true
                                            selectByMouse: true
                                            wrapMode: TextEdit.Wrap
                                            color: theme.foreground
                                            opacity: (win.inspectorTab === 1 && crossComputerInput.logText.length === 0) ? 0.58 : 0.92
                                            font.family: "monospace"
                                            font.pixelSize: 12
                                            background: null
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        WfStatusBar {
            statusText: crossComputerInput.starting
                ? qsTr("Starting…")
                : (crossComputerInput.running
                   ? qsTr("Sharing active")
                   : (crossComputerInput.dirty
                      ? qsTr("Unsaved changes")
                      : (crossComputerInput.providerAvailable ? qsTr("Idle") : qsTr("Provider missing"))))
            statusTone: crossComputerInput.running
                ? "active"
                : ((crossComputerInput.dirty || crossComputerInput.allowUnverifiedPairing) ? "warning" : "idle")
            message: crossComputerInput.message
        }
    }

    WfDialog {
        id: startConfirm
        objectName: "albatrossConfirmation"
        title: qsTr("Review cross-computer input session")
        standardButtons: Dialog.Ok | Dialog.Cancel
        onAccepted: crossComputerInput.startSession()
        contentItem: ColumnLayout {
            LayoutMirroring.enabled: win.rtl
            LayoutMirroring.childrenInherit: true
            spacing: 10

            WfCard {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(320, win.height - 300)
                recessed: true

                ScrollView {
                    anchors.fill: parent
                    anchors.margins: 8
                    contentWidth: availableWidth
                    clip: true

                    TextArea {
                        objectName: "albatrossReviewText"
                        text: crossComputerInput.review
                        textFormat: TextEdit.PlainText
                        readOnly: true
                        selectByMouse: true
                        wrapMode: TextEdit.Wrap
                        color: theme.foreground
                        font.family: "monospace"
                        font.pixelSize: 12
                        background: null
                    }
                }
            }

            Label {
                Layout.fillWidth: true
                text: qsTr("Only share input with trusted computers whose SHA-256 DTLS certificate fingerprint you have verified. Press the emergency release chord at any time to return keyboard and mouse control to this machine.")
                textFormat: Text.PlainText
                font.pixelSize: 12
                color: theme.foreground
                opacity: 0.72
                wrapMode: Text.Wrap
            }
        }
    }

    WfDialog {
        id: discardDialog
        objectName: "albatrossDiscard"
        title: qsTr("Discard unsaved changes?")
        standardButtons: Dialog.Discard | Dialog.Cancel
        onDiscarded: win.proceed(win.pendingAction)
        contentItem: Label {
            text: qsTr("Your peer configuration changes have not been saved.")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: theme.foreground
            LayoutMirroring.enabled: win.rtl
        }
    }

    WfHelpOverlay {
        id: help
        objectName: "albatrossHelp"
        rtl: win.rtl
        heading: qsTr("Albatross shortcuts")
        summary: qsTr("Share one keyboard and mouse across LAN computers over DTLS UDP via lan-mouse, with pinned SHA-256 certificate fingerprints, an emergency release chord, and zero background network listeners when idle.")
        shortcuts: [
            { keys: "Ctrl+N", action: qsTr("Add peer") },
            { keys: "Ctrl+S", action: qsTr("Save profile") },
            { keys: "Ctrl+Enter", action: qsTr("Review & start") },
            { keys: "Ctrl+R", action: qsTr("Refresh") },
            { keys: "F1", action: qsTr("Show or hide keyboard shortcuts") },
            { keys: "Escape / Ctrl+W", action: qsTr("Close") }
        ]
    }

    Shortcut { sequence: "Ctrl+N"; enabled: !help.opened && crossComputerInput.peers.length < 4 && !crossComputerInput.running && !crossComputerInput.starting; onActivated: crossComputerInput.addPeer() }
    Shortcut { sequence: "Ctrl+S"; enabled: !help.opened && crossComputerInput.dirty; onActivated: crossComputerInput.save() }
    Shortcut { sequence: "Ctrl+Return"; enabled: !help.opened && !crossComputerInput.running && !crossComputerInput.starting; onActivated: win.reviewStart() }
    Shortcut { sequence: "Ctrl+R"; enabled: !help.opened; onActivated: crossComputerInput.refreshEnvironment() }
    Shortcut { sequence: "Ctrl+W"; enabled: !help.opened; onActivated: win.close() }
    Shortcut { sequence: "Escape"; enabled: !help.opened; onActivated: win.close() }
    Shortcut { sequence: "F1"; onActivated: help.opened ? help.close() : help.open() }
}
