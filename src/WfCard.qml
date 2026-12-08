import QtQuick

// Subtle tonal panel card that replaces stark 1px foreground wireframe boxes.
Rectangle {
    id: card
    property bool accented: false
    property bool recessed: false

    radius: theme.radius
    color: {
        if (card.accented)
            return Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, theme.light ? 0.09 : 0.1)
        if (card.recessed)
            return theme.light ? Qt.darker(theme.background, 1.035) : Qt.darker(theme.background, 1.18)
        return Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, theme.light ? 0.04 : 0.036)
    }
    border.width: 1
    border.color: card.accented
        ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.32)
        : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, theme.light ? 0.11 : 0.085)
}
