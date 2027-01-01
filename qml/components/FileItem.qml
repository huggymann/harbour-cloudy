// SPDX-License-Identifier: GPL-3.0-only
// The content of one row (list) or tile (grid).
import QtQuick 2.6
import Sailfish.Silica 1.0

Item {
    id: item

    property var entry
    property bool grid
    property bool showFolder // views across folders name the folder
    property bool highlighted

    readonly property string info: {
        var parts = []
        if (showFolder) {
            var path = entry.originalPath || entry.path
            parts.push(path.substring(0, path.lastIndexOf("/")) || "/")
        }
        if (!isNaN(entry.modified)) parts.push(Format.formatDate(entry.modified, Formatter.DurationElapsed))
        parts.push(Format.formatFileSize(entry.size))
        return parts.join(" · ")
    }

    FileIcon {
        id: icon
        entry: item.entry
        x: item.grid ? 0 : Theme.horizontalPageMargin
        width: item.grid ? parent.width : Theme.itemSizeSmall
        height: item.grid ? parent.height - (caption.visible ? caption.height : 0) : width
        anchors.verticalCenter: item.grid ? undefined : parent.verticalCenter
    }
    Label {
        id: caption
        visible: item.grid
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: Theme.paddingSmall }
        textFormat: Text.PlainText
        text: item.entry.name
        truncationMode: TruncationMode.Fade
        font.pixelSize: Theme.fontSizeExtraSmall
        highlighted: item.highlighted
    }
    Column {
        visible: !item.grid
        anchors {
            left: icon.right
            leftMargin: Theme.paddingMedium
            right: parent.right
            rightMargin: Theme.horizontalPageMargin
            verticalCenter: parent.verticalCenter
        }
        Label {
            width: parent.width
            textFormat: Text.PlainText
            text: item.entry.name
            truncationMode: TruncationMode.Fade
            highlighted: item.highlighted
        }
        Label {
            width: parent.width
            textFormat: Text.PlainText
            text: item.info
            truncationMode: TruncationMode.Fade
            font.pixelSize: Theme.fontSizeExtraSmall
            color: item.highlighted ? Theme.secondaryHighlightColor : Theme.secondaryColor
        }
    }
}
