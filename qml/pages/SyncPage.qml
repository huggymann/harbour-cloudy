// SPDX-License-Identifier: GPL-3.0-only
// The folders that are on the server and on the phone.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    function state(folder) {
        //% "Synchronising"
        return folder.busy ? qsTrId("cloudy-sync-busy")
             : folder.error !== "" ? folder.error
             //% "%n deleted file(s): tap to decide"
             : folder.gone > 0 ? qsTrId("cloudy-sync-gone", folder.gone)
             //% "Last time: %1"
             : folder.last ? qsTrId("cloudy-sync-last").arg(Format.formatDate(folder.last, Formatter.DurationElapsed))
             //% "Not yet"
             : qsTrId("cloudy-sync-never")
    }
    function add() {
        var chooser = pageStack.push(Qt.resolvedUrl("FolderPage.qml"), { heading: newText.text })
        chooser.picked.connect(function(folder) { next.folder = folder; next.start() })
    }

    Timer { // when the chooser is gone
        id: next
        property string folder
        interval: 50
        repeat: true
        onTriggered: {
            if (pageStack.busy || page.status !== PageStatus.Active) return
            stop()
            pageStack.push(Qt.resolvedUrl("SyncDialog.qml"), { remote: folder })
        }
    }

    SilicaListView {
        anchors.fill: parent
        model: folderSync.folders
        PullDownMenu {
            MenuItem {
                id: newText
                //% "Synchronise a folder"
                text: qsTrId("cloudy-sync-add")
                onClicked: page.add()
            }
            MenuItem {
                visible: folderSync.folders.length > 0
                //% "Synchronise now"
                text: qsTrId("cloudy-sync-now")
                onClicked: folderSync.sync()
            }
        }
        header: PageHeader {
            title: qsTrId("cloudy-sync-title")
            description: transfers.paused ? qsTrId("cloudy-transfers-paused") : ""
        }
        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeMedium
            onClicked: pageStack.push(Qt.resolvedUrl("SyncFolderPage.qml"), { folderId: modelData.id })
            Icon {
                id: icon
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                source: "image://theme/" + (modelData.both ? "icon-m-sync" : "icon-m-cloud-download")
                highlighted: item.highlighted
                opacity: busy.running ? 0 : 1
            }
            BusyIndicator {
                id: busy
                anchors.centerIn: icon
                size: BusyIndicatorSize.Small
                running: modelData.busy
            }
            Column {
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
                    text: modelData.remote
                    truncationMode: TruncationMode.Fade
                    highlighted: item.highlighted
                }
                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: page.state(modelData)
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: !modelData.busy && (modelData.error !== "" || modelData.gone > 0) ? Theme.errorColor : Theme.secondaryColor
                }
            }
        }
        ViewPlaceholder {
            enabled: folderSync.folders.length === 0
            //% "No synchronised folders"
            text: qsTrId("cloudy-sync-none")
            //% "Pull down to keep a folder of the server on the phone"
            hintText: qsTrId("cloudy-sync-none-hint")
        }
        VerticalScrollDecorator {}
    }
}
