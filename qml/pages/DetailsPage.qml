// SPDX-License-Identifier: GPL-3.0-only
// One file or folder: preview, everything that can be done with it, and its properties.
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Share 1.0
import "../components"

Page {
    id: page

    property var entry
    property string local: transfers.localFile(entry)
    property string wanted // "open" or "send" when the download is done
    readonly property bool viewable: app.viewer(entry) !== ""
    readonly property bool canWrite: entry.permissions.indexOf("W") >= 0

    function reload() {
        cloud.stat(page, entry.path, function(error, data) {
            app.report(error)
            if (!error && data) { entry = data; local = transfers.localFile(data) }
        })
    }
    function finish() {
        var what = wanted
        wanted = ""
        if (what === "open")
            app.openLocal(local)
        else if (what === "send")
            share.trigger()
    }
    function fetch(what) {
        wanted = what
        if (local !== "")
            finish()
        else
            transfers.download(entry)
    }

    Connections {
        target: transfers
        onDownloaded: if (remote === page.entry.path) { page.local = local; page.finish() }
        onFailed: if (remote === page.entry.path) page.wanted = ""
    }
    ShareAction {
        id: share
        resources: page.local !== "" ? [app.fileUrl(page.local)] : []
        mimeType: page.entry.mime
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width

            PageHeader { title: page.entry.name }
            BackgroundItem {
                width: parent.width
                height: page.entry.hasPreview ? width * 0.6 : Theme.itemSizeHuge
                onClicked: page.viewable ? app.view(page.entry) : page.fetch("open")
                FileIcon { anchors.fill: parent; entry: page.entry; crop: false }
            }
            Item { width: 1; height: Theme.paddingMedium }

            MenuEntry {
                visible: page.viewable
                icon: "image://theme/icon-m-play"
                text: qsTrId("cloudy-open")
                onClicked: app.view(page.entry)
            }
            MenuEntry {
                visible: !page.entry.isDir
                icon: "image://theme/icon-m-redirect"
                text: page.wanted === "open"
                      //% "Downloading…"
                      ? qsTrId("cloudy-details-downloading")
                      //% "Open in another app"
                      : qsTrId("cloudy-details-openwith")
                onClicked: page.fetch("open")
            }
            MenuEntry {
                visible: !page.entry.isDir
                icon: "image://theme/icon-m-send"
                text: page.wanted === "send" ? qsTrId("cloudy-details-downloading")
                      //% "Send"
                      : qsTrId("cloudy-details-send")
                onClicked: page.fetch("send")
            }
            MenuEntry {
                icon: "image://theme/icon-m-cloud-download"
                visible: page.local === "" || !transfers.isSynced(page.entry)
                text: page.local !== "" ? qsTrId("cloudy-local-remove")
                      //% "Download"
                      : qsTrId("cloudy-details-download")
                onClicked: {
                    if (page.local !== "") {
                        var path = page.entry.path
                        Remorse.popupAction(page, qsTrId("cloudy-files-deleting"), function() {
                            transfers.removeLocal(path)
                            page.local = ""
                        })
                    } else {
                        transfers.download(page.entry)
                    }
                }
            }
            MenuEntry {
                visible: page.entry.permissions.indexOf("R") >= 0
                icon: "image://theme/icon-m-share"
                text: qsTrId("cloudy-share-title")
                onClicked: pageStack.push(Qt.resolvedUrl("SharePage.qml"), { entry: page.entry })
            }
            MenuEntry {
                icon: "image://theme/icon-m-favorite" + (page.entry.favorite ? "-selected" : "")
                text: page.entry.favorite ? qsTrId("cloudy-files-unfavorite") : qsTrId("cloudy-files-favorite")
                onClicked: cloud.setFavorite(page, page.entry.path, !page.entry.favorite,
                                             function(error) { app.report(error); page.reload() })
            }
            MenuEntry {
                icon: "image://theme/icon-m-chat"
                text: qsTrId("cloudy-comments-title") + (page.entry.unreadComments ? " (" + page.entry.unreadComments + ")" : "")
                onClicked: pageStack.push(Qt.resolvedUrl("CommentsPage.qml"), { entry: page.entry })
            }
            MenuEntry {
                visible: !page.entry.isDir && !!cloud.capabilities.files && !!cloud.capabilities.files.versioning
                icon: "image://theme/icon-m-history"
                text: qsTrId("cloudy-versions-title")
                onClicked: pageStack.push(Qt.resolvedUrl("VersionsPage.qml"), { entry: page.entry })
            }
            MenuEntry {
                visible: !page.entry.isDir && page.canWrite && !!cloud.capabilities.files && !!cloud.capabilities.files.locking
                icon: "image://theme/icon-m-device-lock"
                text: page.entry.locked
                      //% "Unlock"
                      ? qsTrId("cloudy-details-unlock")
                      //% "Lock for others"
                      : qsTrId("cloudy-details-lock")
                onClicked: cloud.setLocked(page, page.entry.path, !page.entry.locked,
                                           function(error) { app.report(error); page.reload() })
            }
            MenuEntry {
                visible: page.entry.received
                icon: "image://theme/icon-m-clear"
                text: qsTrId("cloudy-share-leave")
                onClicked: Remorse.popupAction(page, qsTrId("cloudy-share-leaving"), function() {
                    cloud.remove(page, page.entry.path, function(error) {
                        app.report(error)
                        if (!error && pageStack.currentPage === page) pageStack.pop()
                    })
                })
            }
            MenuEntry {
                icon: "image://theme/icon-m-website"
                text: qsTrId("cloudy-open-browser")
                onClicked: Qt.openUrlExternally(cloud.server + "/index.php/f/" + page.entry.fileId)
            }

            SectionHeader { text: qsTrId("cloudy-files-details") }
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
