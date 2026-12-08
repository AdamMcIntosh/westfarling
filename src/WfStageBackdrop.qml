import QtQuick

// Recessed studio artboard surface with a subtle architectural dot grid.
Rectangle {
    id: backdrop
    color: theme.light ? Qt.darker(theme.background, 1.04) : Qt.darker(theme.background, 1.24)

    readonly property color dotColor: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b,
                                              theme.light ? 0.095 : 0.07)
    onDotColorChanged: dots.requestPaint()

    Canvas {
        id: dots
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            if (width <= 0 || height <= 0)
                return
            ctx.fillStyle = backdrop.dotColor
            const step = 24
            const offset = 12
            for (let y = offset; y < height; y += step) {
                for (let x = offset; x < width; x += step) {
                    ctx.fillRect(x, y, 1.5, 1.5)
                }
            }
        }
    }
}
