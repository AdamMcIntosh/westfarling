import QtQuick

// Unified tonal capsule for related toolbar buttons, mode switches, or zoom
// controls so groups read as a single instrument rather than loose boxes.
Rectangle {
    id: group
    default property alias content: row.data
    property int padding: 3
    property int spacing: 2

    implicitWidth: row.implicitWidth + padding * 2
    implicitHeight: row.implicitHeight + padding * 2
    radius: Math.min(4, theme.radius)
    color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, theme.light ? 0.05 : 0.045)
    border.width: 1
    border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, theme.light ? 0.11 : 0.085)

    Row {
        id: row
        anchors.centerIn: parent
        spacing: group.spacing
    }
}
