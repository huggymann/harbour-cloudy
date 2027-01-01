// SPDX-License-Identifier: GPL-3.0-only
// One synchronised folder: its state, and what to do about deleted files.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    property int folderId
    property var folder: find()
    property var deletions: folderSync.deletions(folderId)
    function find() {
        var all = folderSync.folders
        for (var i = 0; i < all.length; ++i)
            if (all[i].id === folderId) return all[i]
        return { remote: "", local: "", both: false, busy: false, error: "", gone: 0, kept: 0 }
    }
    Connections {
        target: folderSync
        onChanged: { page.folder = page.find(); page.deletions = folderSync.deletions(page.folderId) }
    }

    SilicaListView {
        id: list
        anchors.fill: parent
        model: page.deletions
        PullDownMenu {
            MenuItem {
                //% "End the synchronisation"
                text: qsTrId("cloudy-sync-end")
                onClicked: Remorse.popupAction(page, text, function() {
                    folderSync.remove(page.folderId)
                    pageStack.pop()
                })
            }
            MenuItem {
                text: qsTrId("cloudy-open")
                onClicked: pageStack.push(Qt.resolvedUrl("FilesPage.qml"), { path: page.folder.remote,
                                              title: page.folder.remote.substring(page.folder.remote.lastIndexOf("/") + 1) })
            }
            MenuItem {
                text: qsTrId("cloudy-sync-now")
                enabled: !page.folder.busy
                onClicked: folderSync.sync(page.folderId)
            }
        }
        header: Column {
            width: list.width
            onHeightChanged: if (list.contentY <= 0) list.positionViewAtBeginning() // see FilesView
            PageHeader {
                title: page.folder.remote
                //% "On the phone: %1"
                description: qsTrId("cloudy-sync-where").arg(page.folder.local.replace(StandardPaths.home + "/", ""))
            }
            DetailItem {
                //% "State"
                label: qsTrId("cloudy-sync-state")
                value: page.folder.busy ? qsTrId("cloudy-sync-busy")
                     : page.folder.error !== "" ? page.folder.error
                     : page.folder.last ? qsTrId("cloudy-sync-last").arg(Format.formatDate(page.folder.last, Formatter.DurationElapsed))
                     : qsTrId("cloudy-sync-never")
            }
            DetailItem {
                visible: page.folder.kept > 0
                //% "Changed on both sides"
                label: qsTrId("cloudy-sync-kept")
                //% "%n file(s). The phone's version has “(phone)” in its name"
                value: qsTrId("cloudy-sync-kept-count", page.folder.kept)
            }
            SyncDirection { both: page.folder.both; onChosen: folderSync.setBoth(page.folderId, both) }
            Column {
                width: parent.width
                visible: page.deletions.length > 0
                spacing: Theme.paddingMedium
                SectionHeader {
                    //% "Deleted files"
                    text: qsTrId("cloudy-sync-deleted")
                }
                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.secondaryHighlightColor
                    //% "These files were deleted on one side. Delete them on the other side as well? On the phone that is final; on the server they go to the deleted files."
                    text: qsTrId("cloudy-sync-deleted-hint")
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    preferredWidth: Theme.buttonWidthLarge
                    enabled: !page.folder.busy
                    //% "Delete %n file(s)"
                    text: qsTrId("cloudy-sync-erase", page.deletions.length)
                    onClicked: Remorse.popupAction(page, qsTrId("cloudy-files-deleting"), function() { folderSync.decide(page.folderId, true) })
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    preferredWidth: Theme.buttonWidthLarge
                    enabled: !page.folder.busy
                    text: page.folder.both
                          //% "Bring them back"
                          ? qsTrId("cloudy-sync-restore")
                          //% "Keep them on the phone"
                          : qsTrId("cloudy-sync-keep")
                    onClicked: folderSync.decide(page.folderId, false)
                }
                Item { width: 1; height: Theme.paddingMedium }
            }
        }
        delegate: Column {
            x: Theme.horizontalPageMargin
            width: list.width - 2 * x
            bottomPadding: Theme.paddingMedium
            Label {
                width: parent.width
                textFormat: Text.PlainText
                text: modelData.path
                truncationMode: TruncationMode.Fade
            }
            Label {
                width: parent.width
                font.pixelSize: Theme.fontSizeExtraSmall
                color: Theme.secondaryColor
                text: modelData.here
                      //% "Deleted on the phone"
                      ? qsTrId("cloudy-sync-deleted-here")
                      //% "Deleted on the server"
                      : qsTrId("cloudy-sync-deleted-there")
            }
        }
        VerticalScrollDecorator {}
    }
}
