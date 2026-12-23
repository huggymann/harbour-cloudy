// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page
    property var entry

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            PageHeader { title: page.entry.name }
            FileIcon {
                width: parent.width
                height: page.entry.hasPreview ? width * 0.6 : Theme.itemSizeHuge
                entry: page.entry
            }
            Item { width: 1; height: Theme.paddingLarge }
            DetailItem {
                //% "Folder"
                label: qsTrId("cloudy-details-folder")
                value: page.entry.path.substring(0, page.entry.path.lastIndexOf("/")) || "/"
            }
            DetailItem {
                //% "Size"
                label: qsTrId("cloudy-details-size")
                value: Format.formatFileSize(page.entry.size)
            }
            DetailItem {
                //% "Modified"
                label: qsTrId("cloudy-details-modified")
                value: Format.formatDate(page.entry.modified, Formatter.DateFull) + " "
                       + Format.formatDate(page.entry.modified, Formatter.TimeValue)
            }
            DetailItem {
                visible: !page.entry.isDir
                //% "Type"
                label: qsTrId("cloudy-details-type")
                value: page.entry.mime
            }
            DetailItem {
                visible: page.entry.owner !== ""
                //% "Owner"
                label: qsTrId("cloudy-details-owner")
                value: page.entry.owner
            }
        }
        VerticalScrollDecorator {}
    }
}
