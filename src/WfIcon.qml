import QtQuick

// Crisp vector icons drawn directly on a 16x16 logical grid so every control
// renders cleanly across light/dark themes, HiDPI scales, and CI containers
// that carry only DejaVu text fonts.
Canvas {
    id: icon
    property string name: ""
    property color color: theme.foreground
    property int size: 16

    implicitWidth: size
    implicitHeight: size
    width: size
    height: size
    antialiasing: true

    onNameChanged: requestPaint()
    onColorChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        if (width <= 0 || height <= 0 || name.length === 0)
            return

        ctx.save()
        ctx.scale(width / 16.0, height / 16.0)
        ctx.strokeStyle = icon.color
        ctx.fillStyle = icon.color
        ctx.lineWidth = 1.55
        ctx.lineCap = "round"
        ctx.lineJoin = "round"

        if (name === "cast" || name === "live") {
            ctx.beginPath()
            ctx.rect(2, 3, 12, 8.5)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(5.5, 14)
            ctx.lineTo(10.5, 14)
            ctx.moveTo(8, 11.5)
            ctx.lineTo(8, 14)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(8, 7.25, 1.7, 0, Math.PI * 2)
            ctx.fill()
        } else if (name === "capture") {
            ctx.beginPath()
            ctx.moveTo(2, 5.2); ctx.lineTo(2, 2.5); ctx.lineTo(4.7, 2.5)
            ctx.moveTo(11.3, 2.5); ctx.lineTo(14, 2.5); ctx.lineTo(14, 5.2)
            ctx.moveTo(14, 10.8); ctx.lineTo(14, 13.5); ctx.lineTo(11.3, 13.5)
            ctx.moveTo(4.7, 13.5); ctx.lineTo(2, 13.5); ctx.lineTo(2, 10.8)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(8, 8, 2.5, 0, Math.PI * 2)
            ctx.stroke()
        } else if (name === "image") {
            ctx.beginPath()
            ctx.rect(2, 2.5, 12, 11)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(5.4, 6, 1.15, 0, Math.PI * 2)
            ctx.fill()
            ctx.beginPath()
            ctx.moveTo(2.6, 12.6)
            ctx.lineTo(6.6, 8.8)
            ctx.lineTo(9.4, 11.2)
            ctx.lineTo(11.4, 9.4)
            ctx.lineTo(13.5, 12.6)
            ctx.stroke()
        } else if (name === "freeze") {
            ctx.beginPath()
            ctx.moveTo(5.75, 3.5); ctx.lineTo(5.75, 12.5)
            ctx.moveTo(10.25, 3.5); ctx.lineTo(10.25, 12.5)
            ctx.stroke()
        } else if (name === "stop") {
            ctx.beginPath()
            ctx.rect(4, 4, 8, 8)
            ctx.fill()
        } else if (name === "close") {
            ctx.beginPath()
            ctx.moveTo(4, 4); ctx.lineTo(12, 12)
            ctx.moveTo(12, 4); ctx.lineTo(4, 12)
            ctx.stroke()
        } else if (name === "pen") {
            ctx.beginPath()
            ctx.moveTo(11.3, 2.3)
            ctx.lineTo(13.7, 4.7)
            ctx.lineTo(5.6, 12.8)
            ctx.lineTo(2.4, 13.6)
            ctx.lineTo(3.2, 10.4)
            ctx.closePath()
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(9.6, 4.0)
            ctx.lineTo(12.0, 6.4)
            ctx.stroke()
        } else if (name === "highlighter") {
            ctx.beginPath()
            ctx.moveTo(9.8, 2.2)
            ctx.lineTo(13.4, 5.8)
            ctx.lineTo(7.4, 11.8)
            ctx.lineTo(3.8, 8.2)
            ctx.closePath()
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(3.8, 10.6)
            ctx.lineTo(2.5, 13.2)
            ctx.lineTo(5.6, 11.8)
            ctx.moveTo(2.5, 14)
            ctx.lineTo(13.5, 14)
            ctx.stroke()
        } else if (name === "arrow") {
            ctx.beginPath()
            ctx.moveTo(3, 13)
            ctx.lineTo(13, 3)
            ctx.moveTo(7.5, 3)
            ctx.lineTo(13, 3)
            ctx.lineTo(13, 8.5)
            ctx.stroke()
        } else if (name === "line") {
            ctx.beginPath()
            ctx.moveTo(3.5, 12.5)
            ctx.lineTo(12.5, 3.5)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(3.5, 12.5, 1.35, 0, Math.PI * 2)
            ctx.arc(12.5, 3.5, 1.35, 0, Math.PI * 2)
            ctx.fill()
        } else if (name === "rectangle") {
            ctx.beginPath()
            ctx.rect(2.5, 3.5, 11, 9)
            ctx.stroke()
        } else if (name === "pan") {
            ctx.beginPath()
            ctx.moveTo(8, 2); ctx.lineTo(8, 14)
            ctx.moveTo(2, 8); ctx.lineTo(14, 8)
            ctx.moveTo(6.2, 3.8); ctx.lineTo(8, 2); ctx.lineTo(9.8, 3.8)
            ctx.moveTo(6.2, 12.2); ctx.lineTo(8, 14); ctx.lineTo(9.8, 12.2)
            ctx.moveTo(3.8, 6.2); ctx.lineTo(2, 8); ctx.lineTo(3.8, 9.8)
            ctx.moveTo(12.2, 6.2); ctx.lineTo(14, 8); ctx.lineTo(12.2, 9.8)
            ctx.stroke()
        } else if (name === "undo") {
            ctx.beginPath()
            ctx.moveTo(3.2, 6.2)
            ctx.lineTo(6.2, 3.2)
            ctx.moveTo(3.2, 6.2)
            ctx.lineTo(6.2, 9.2)
            ctx.moveTo(3.5, 6.2)
            ctx.lineTo(9.8, 6.2)
            ctx.arc(9.8, 9.5, 3.3, -Math.PI / 2, Math.PI / 2, false)
            ctx.lineTo(6.5, 12.8)
            ctx.stroke()
        } else if (name === "redo") {
            ctx.beginPath()
            ctx.moveTo(12.8, 6.2)
            ctx.lineTo(9.8, 3.2)
            ctx.moveTo(12.8, 6.2)
            ctx.lineTo(9.8, 9.2)
            ctx.moveTo(12.5, 6.2)
            ctx.lineTo(6.2, 6.2)
            ctx.arc(6.2, 9.5, 3.3, -Math.PI / 2, Math.PI / 2, true)
            ctx.lineTo(9.5, 12.8)
            ctx.stroke()
        } else if (name === "clear" || name === "trash") {
            ctx.beginPath()
            ctx.moveTo(3, 4.5); ctx.lineTo(13, 4.5)
            ctx.moveTo(6, 4.5); ctx.lineTo(6, 2.8); ctx.lineTo(10, 2.8); ctx.lineTo(10, 4.5)
            ctx.moveTo(4.4, 4.5); ctx.lineTo(5.0, 13.2); ctx.lineTo(11.0, 13.2); ctx.lineTo(11.6, 4.5)
            ctx.moveTo(6.8, 7.2); ctx.lineTo(6.8, 10.8)
            ctx.moveTo(9.2, 7.2); ctx.lineTo(9.2, 10.8)
            ctx.stroke()
        } else if (name === "plus") {
            ctx.beginPath()
            ctx.moveTo(8, 3.5); ctx.lineTo(8, 12.5)
            ctx.moveTo(3.5, 8); ctx.lineTo(12.5, 8)
            ctx.stroke()
        } else if (name === "minus") {
            ctx.beginPath()
            ctx.moveTo(3.5, 8); ctx.lineTo(12.5, 8)
            ctx.stroke()
        } else if (name === "fit") {
            ctx.beginPath()
            ctx.moveTo(2.5, 5.5); ctx.lineTo(2.5, 2.5); ctx.lineTo(5.5, 2.5)
            ctx.moveTo(10.5, 2.5); ctx.lineTo(13.5, 2.5); ctx.lineTo(13.5, 5.5)
            ctx.moveTo(13.5, 10.5); ctx.lineTo(13.5, 13.5); ctx.lineTo(10.5, 13.5)
            ctx.moveTo(5.5, 13.5); ctx.lineTo(2.5, 13.5); ctx.lineTo(2.5, 10.5)
            ctx.stroke()
        } else if (name === "help") {
            ctx.beginPath()
            ctx.arc(8, 6.2, 2.4, Math.PI * 0.9, Math.PI * 0.15, false)
            ctx.quadraticCurveTo(10.4, 7.8, 8.3, 8.8)
            ctx.lineTo(8, 9.8)
            ctx.stroke()
            ctx.beginPath()
            ctx.arc(8, 12.6, 0.95, 0, Math.PI * 2)
            ctx.fill()
        } else if (name === "search") {
            ctx.beginPath()
            ctx.arc(7, 7, 4.2, 0, Math.PI * 2)
            ctx.moveTo(10.2, 10.2)
            ctx.lineTo(13.5, 13.5)
            ctx.stroke()
        } else if (name === "copy") {
            ctx.beginPath()
            ctx.rect(5.2, 5.2, 8, 8.2)
            ctx.stroke()
            ctx.beginPath()
            ctx.moveTo(3.2, 10.5)
            ctx.lineTo(2.6, 10.5)
            ctx.lineTo(2.6, 2.6)
            ctx.lineTo(10.5, 2.6)
            ctx.lineTo(10.5, 3.2)
            ctx.stroke()
        } else if (name === "check") {
            ctx.beginPath()
            ctx.moveTo(3, 8.4)
            ctx.lineTo(6.5, 11.8)
            ctx.lineTo(13.2, 4.5)
            ctx.stroke()
        } else if (name === "present") {
            ctx.beginPath()
            ctx.rect(2, 2.5, 12, 8.2)
            ctx.moveTo(8, 10.7); ctx.lineTo(8, 13.8)
            ctx.moveTo(5, 13.8); ctx.lineTo(11, 13.8)
            ctx.moveTo(5, 8.2); ctx.lineTo(7.4, 5.8); ctx.lineTo(9.1, 7.4); ctx.lineTo(11.3, 4.8)
            ctx.stroke()
        }
        ctx.restore()
    }
}
