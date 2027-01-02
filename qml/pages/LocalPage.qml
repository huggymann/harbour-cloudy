// SPDX-License-Identifier: GPL-3.0-only
// The files that are on the phone; works without a connection.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page
    property var files: transfers.localFiles()

    Connections { target: transfers; onLocalFilesChanged: page.files = transfers.localFiles() }

    SilicaListView {
        anchors.fill: parent
        model: page.files
        header: PageHeader {
            //% "On this phone"
            title: qsTrId("cloudy-menu-local")
            // Not if some are still in the folder chosen before.
            description: page.files.every(function(f) { return f.local.indexOf(transfers.downloadFolder + "/Cloudy/") === 0 })
                         ? transfers.downloadFolder.replace(StandardPaths.home + "/", "") + "/Cloudy" : ""
        }
        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeMedium
            onClicked: app.openLocal(modelData.local)
            menu: ContextMenu {
                MenuItem {
                    //% "Remove from phone"
                    text: qsTrId("cloudy-local-remove")
                    onClicked: {
                        var path = modelData.path
                        item.remorseAction(qsTrId("cloudy-files-deleting"), function() { transfers.removeLocal(path) })
                    }
                }
            }
            Column {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: modelData.name
                    truncationMode: TruncationMode.Fade
                    highlighted: item.highlighted
                }
                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: modelData.path.substring(0, modelData.path.lastIndexOf("/")) + "/ · " + Format.formatFileSize(modelData.size)
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
            }
        }
        ViewPlaceholder {
            enabled: page.files.length === 0
            //% "Files you download appear here"
            text: qsTrId("cloudy-local-none")
        }
        VerticalScrollDecorator {}
    }
}
