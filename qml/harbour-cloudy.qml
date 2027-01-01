// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0
import Nemo.KeepAlive 1.2
import Nemo.Notifications 1.0

ApplicationWindow {
    id: app

    // The server's colour, made readable on the ambience.
    readonly property color accent: Theme.highlightFromColor(cloud.color, Theme.colorScheme)
    property var notifications: []

    property double hiddenSince: 0 // when the app went to the background

    function lock() {
        if (settings.locked && pageStack.currentPage && !pageStack.currentPage.isLock)
            pageStack.push(Qt.resolvedUrl("pages/LockPage.qml"), {}, PageStackAction.Immediate)
    }
    function reset() {
        if (accounts.state === "none")
            pageStack.replaceAbove(null, Qt.resolvedUrl("pages/LoginPage.qml"), {}, PageStackAction.Immediate)
        else
            pageStack.replaceAbove(null, Qt.resolvedUrl("pages/MainPage.qml"), {}, PageStackAction.Immediate)
        if (devPage !== "" && accounts.state === "ready") {
            var dev = devPage.split(" ") // Page.qml {"property":"value"}
            var properties = dev[1] ? JSON.parse(dev[1]) : {}
            if (properties.stat) // the page wants the entry of this path
                cloud.stat(app, properties.stat, function(error, entry) {
                    pageStack.push(Qt.resolvedUrl("pages/" + dev[0]), { entry: entry }, PageStackAction.Immediate)
                })
            else
                pageStack.push(Qt.resolvedUrl("pages/" + dev[0]), properties, PageStackAction.Immediate)
        }
        lock()
    }
    // Shows a server error; use as the callback of file operations.
    function report(error) {
        if (error)
            Notices.show(error, Notice.Long, Notice.Center)
    }
    function fileUrl(path) {
        return "file://" + path.split("/").map(encodeURIComponent).join("/")
    }
    function openLocal(path) {
        if (!Qt.openUrlExternally(fileUrl(path)))
            //% "No app can open this file"
            report(qsTrId("cloudy-open-noapp"))
    }
    // The page that shows this kind of file, "" if there is none.
    function viewer(entry) {
        if (entry.isDir) return ""
        if (/^image\//.test(entry.mime) && entry.hasPreview) return "ImagePage.qml"
        if (/^(video|audio)\//.test(entry.mime)) return "MediaPage.qml"
        if ((/^text\/(?!vcard|calendar)/.test(entry.mime) || /\/(json|xml|javascript|x-sh|yaml)$/.test(entry.mime))
                && entry.size <= 1000000) return "TextPage.qml"
        return ""
    }
    function isMedia(entry) { return !entry.isDir && /^(image|video)\//.test(entry.mime) }
    // files: the FileModel it came from, if any; the image viewer swipes through its images.
    // album: they are photos of an album (see AlbumPage).
    function view(entry, files, album) {
        var page = viewer(entry)
        if (page === "")
            pageStack.push(Qt.resolvedUrl("pages/DetailsPage.qml"), { entry: entry })
        else if (page === "ImagePage.qml" && files) {
            var images = files.images()
            pageStack.push(Qt.resolvedUrl("pages/" + page), { images: images, current: images.rowOf(entry.path), album: !!album })
        } else
            pageStack.push(Qt.resolvedUrl("pages/" + page), { entry: entry })
    }
    // The file with this id; its details page if `details` or if there is no viewer for it.
    function openId(page, fileId, details) {
        cloud.find(page, fileId, function(error, entry) {
            if (error || !entry)
                //% "This file is not among your files"
                report(error || qsTrId("cloudy-open-notyours"))
            else if (entry.isDir) pageStack.push(Qt.resolvedUrl("pages/FilesPage.qml"), { path: entry.path, title: entry.name })
            else if (details) pageStack.push(Qt.resolvedUrl("pages/DetailsPage.qml"), { entry: entry })
            else view(entry)
        })
    }
    function openPath(page, path) {
        cloud.stat(page, path, function(error, entry) {
            if (error || !entry) report(error)
            else if (entry.isDir) pageStack.push(Qt.resolvedUrl("pages/FilesPage.qml"), { path: entry.path, title: entry.name })
            else pageStack.push(Qt.resolvedUrl("pages/DetailsPage.qml"), { entry: entry })
        })
    }
    // From the cover.
    function search() {
        activate()
        var page = pageStack.currentPage
        if (page && !page.isLock && !page.isSearch)
            pageStack.push(Qt.resolvedUrl("pages/SearchPage.qml"), {}, PageStackAction.Immediate)
    }
    function checkNotifications() {
        if (!cloud.ready || !cloud.capabilities.notifications)
            return
        cloud.ocs(app, "GET", "apps/notifications/api/v2/notifications", {}, function(error, data) {
            if (error || !data) return
            var newest = notifications.length ? notifications[0].notification_id : -1
            if (!Qt.application.active && data.length && data[0].notification_id > newest) {
                notice.summary = data[0].subject
                notice.body = data[0].message
                notice.publish()
            }
            notifications = data
        })
    }

    allowedOrientations: defaultAllowedOrientations
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    Component.onCompleted: if (accounts.state !== "starting") reset()

    Connections {
        target: Qt.application
        onActiveChanged: {
            if (!Qt.application.active)
                app.hiddenSince = Date.now()
            else if (app.hiddenSince > 0 && Date.now() - app.hiddenSince > 60000)
                app.lock()
        }
    }
    KeepAlive { enabled: transfers.active }
    Timer {
        running: cloud.ready
        interval: 5 * 60 * 1000
        repeat: true
        onTriggered: app.checkNotifications()
    }
    Notification { id: notice; appName: "Cloudy"; appIcon: "harbour-cloudy" }
    Connections {
        target: cloud
        onInfoChanged: if (cloud.capabilities.notifications && app.notifications.length === 0) app.checkNotifications()
        onAccountChanged: app.notifications = []
    }
    Connections {
        target: accounts
        onStateChanged: if (accounts.state === "none" || accounts.state === "ready" || pageStack.depth === 0) reset()
        onLoggedIn: reset()
        onOpenBrowser: Qt.openUrlExternally(url)
    }
    Connections {
        target: transfers
        onFailed: app.report(error)
        //% "Your own %1 was kept. The version from the server is %2"
        onKeptLocal: app.report(qsTrId("cloudy-transfer-kept").arg(local.substring(local.lastIndexOf("/") + 1))
                                                              .arg(saved.substring(saved.lastIndexOf("/") + 1)))
        //% "%1 already exists on the server. See Transfers"
        onConflict: app.report(qsTrId("cloudy-transfer-conflict").arg(remote.substring(remote.lastIndexOf("/") + 1)))
    }
}
