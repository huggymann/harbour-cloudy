// SPDX-License-Identifier: GPL-3.0-only
// A file's thumbnail or type icon, with the badges Nextcloud shows: favourite, shared, locked.
import QtQuick 2.6
import Sailfish.Silica 1.0

Item {
    id: icon

    property var entry
    property bool crop: true
    readonly property string mime: entry ? entry.mime : ""
    readonly property string shade: Theme.colorScheme === Theme.LightOnDark ? "-light" : "-dark"

    function typeIcon() {
        if (/^image\//.test(mime)) return "icon-m-file-image"
        if (/^video\//.test(mime)) return "icon-m-file-video"
        if (/^audio\//.test(mime)) return "icon-m-file-audio"
        if (/pdf/.test(mime)) return "icon-m-file-pdf" + shade
        if (/spreadsheet|excel|csv/.test(mime)) return "icon-m-file-spreadsheet" + shade
        if (/presentation|powerpoint/.test(mime)) return "icon-m-file-presentation" + shade
        if (/msword|wordprocessing|opendocument.text|rtf/.test(mime)) return "icon-m-file-formatted" + shade
        if (/^text\/vcard/.test(mime)) return "icon-m-file-vcard"
        if (/^text\//.test(mime)) return "icon-m-file-note" + shade
        if (/zip|tar|compress|7z|rar/.test(mime)) return "icon-m-file-compressed"
        return "icon-m-file-other" + shade
    }

    HighlightImage {
        id: type
        anchors.centerIn: parent
        visible: !thumbnail.visible
        source: !icon.entry ? "" : "image://theme/" + (icon.entry.isDir ? "icon-m-file-folder" : icon.typeIcon())
        color: icon.entry && icon.entry.isDir ? app.accent : Theme.primaryColor
        width: Math.min(icon.width, Theme.iconSizeLarge)
        height: width
        sourceSize { width: width; height: width }
    }
    Image {
        id: thumbnail
        anchors.fill: parent
        visible: status === Image.Ready
        asynchronous: true
        fillMode: icon.crop ? Image.PreserveAspectCrop : Image.PreserveAspectFit
        sourceSize.width: icon.crop ? 256 : 1024
        source: icon.entry && !icon.entry.isDir && icon.entry.hasPreview && cloud.ready
                ? cloud.previewUrl(icon.entry.fileId, icon.entry.etag, icon.crop ? 256 : 1024, icon.crop) : ""
    }
    Row {
        // On the picture or the icon, which may be smaller than the room they have.
        x: (icon.width + Math.min(icon.width, thumbnail.visible ? thumbnail.paintedWidth : type.width)) / 2 - width
        y: (icon.height + Math.min(icon.height, thumbnail.visible ? thumbnail.paintedHeight : type.height)) / 2 - height
        Repeater {
            model: {
                var badges = []
                if (icon.entry && icon.entry.favorite) badges.push("icon-s-favorite")
                if (icon.entry && icon.entry.shared) badges.push("icon-s-repost")
                if (icon.entry && (icon.entry.locked || icon.entry.encrypted)) badges.push("icon-s-secure")
                return badges
            }
            Rectangle {
                width: Theme.iconSizeExtraSmall
                height: width
                radius: width / 2
                color: Theme.rgba(Theme.overlayBackgroundColor, 0.8)
                Icon {
                    anchors.centerIn: parent
                    width: parent.width * 0.8
                    height: width
                    sourceSize { width: width; height: width }
                    source: "image://theme/" + modelData
                    color: modelData === "icon-s-favorite" ? "#ffcc00" : Theme.primaryColor
                }
            }
        }
    }
}
