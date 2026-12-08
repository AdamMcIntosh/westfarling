import QtQuick
import QtQuick.Controls

// Compact 34px studio dropdown replacing oversized Material ComboBox chrome.
ComboBox {
    id: box

    implicitHeight: 34
    implicitWidth: Math.max(120, implicitContentWidth + leftPadding + rightPadding)
    leftPadding: box.mirrored ? 30 : 12
    rightPadding: box.mirrored ? 12 : 30
    topPadding: 5
    bottomPadding: 5
    font.pixelSize: 13
    hoverEnabled: true

    indicator: WfIcon {
        x: box.mirrored ? 10 : box.width - width - 10
        y: (box.availableHeight - height) / 2 + box.topPadding
        name: "chevron-down"
        size: 13
        color: theme.foreground
        opacity: box.enabled ? 0.72 : 0.35
    }

    contentItem: Label {
        text: box.displayText
        textFormat: Text.PlainText
        font: box.font
        color: theme.foreground
        opacity: box.enabled ? 1.0 : 0.4
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        maximumLineCount: 1
    }

    background: Rectangle {
        implicitHeight: 34
        radius: Math.min(4, theme.radius)
        color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b,
                       box.down || box.popup.visible ? 0.11 : (box.hovered && box.enabled ? 0.085 : (theme.light ? 0.055 : 0.05)))
        border.width: box.activeFocus || box.popup.visible ? 1.5 : 1
        border.color: box.activeFocus || box.popup.visible
            ? theme.accent
            : Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, box.hovered && box.enabled ? 0.18 : 0.1)
    }

    delegate: ItemDelegate {
        id: opt
        required property var model
        required property var modelData
        required property int index
        width: box.width
        implicitHeight: 32
        highlighted: box.highlightedIndex === opt.index
        hoverEnabled: true

        background: Rectangle {
            color: opt.highlighted
                ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.18)
                : (opt.hovered ? Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.07) : "transparent")
        }

        contentItem: Label {
            text: box.textRole
                ? ((opt.modelData && opt.modelData[box.textRole] !== undefined)
                    ? String(opt.modelData[box.textRole])
                    : String(opt.model[box.textRole] || ""))
                : String(opt.modelData)
            textFormat: Text.PlainText
            font.pixelSize: 13
            font.weight: box.currentIndex === opt.index ? Font.DemiBold : Font.Normal
            color: box.currentIndex === opt.index ? theme.accent : theme.foreground
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }

    popup: Popup {
        y: box.height + 3
        width: Math.max(box.width, 160)
        implicitHeight: Math.min(280, contentItem.implicitHeight + 8)
        padding: 4

        background: Rectangle {
            color: theme.background
            radius: Math.min(4, theme.radius)
            border.width: 1
            border.color: Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, 0.18)
        }

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: box.popup.visible ? box.delegateModel : null
            currentIndex: box.highlightedIndex
            ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }
        }
    }
}
