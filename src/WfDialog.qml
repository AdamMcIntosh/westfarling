import QtQuick
import QtQuick.Controls

// Styled confirmation and prompt Dialog that keeps standard Qt Dialog signals
// (`accept()`, `reject()`, `opened`, `visible`) intact for tests and keyboard use.
Dialog {
    id: dlg
    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    padding: 20
    topPadding: 14
    bottomPadding: 16
    width: Math.min(540, parent ? parent.width - 48 : 540)

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, theme.light ? 0.28 : 0.52)
    }

    header: Item {
        visible: dlg.title.length > 0
        implicitHeight: dlg.title.length > 0 ? titleLabel.implicitHeight + 26 : 0

        Label {
            id: titleLabel
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            anchors.topMargin: 16
            text: dlg.title
            textFormat: Text.PlainText
            font.pixelSize: 16
            font.weight: Font.DemiBold
            color: theme.foreground
            wrapMode: Text.Wrap
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: 20
            anchors.rightMargin: 20
            height: 1
            color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.1)
        }
    }

    background: Rectangle {
        color: theme.background
        radius: theme.radius
        border.width: 1
        border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.18)
    }
}
