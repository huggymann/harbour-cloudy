// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Share 1.0
import Nemo.KeepAlive 1.2
import Nemo.Notifications 1.0
import "components"

ApplicationWindow {
    id: app

    // The server's colour, made readable on the ambience.
    readonly property color accent: Theme.highlightFromColor(cloud.color, Theme.colorScheme)
    property var notifications: []
    readonly property alias music: musicPlayer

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
            var dev = /^(\S+) ?(.*)$/.exec(devPage).slice(1) // Page.qml {"property":"value"}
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
        if (error && error.length > 50) // a Notice has one line
            tell("Cloudy", error)
        else if (error)
            Notices.show(error, Notice.Long, Notice.Center)
    }
    // For more than the one line of a Notice; it can still be read later.
    function tell(summary, body) {
        message.summary = summary
        message.body = body
        message.replacesId = 0
        message.publish()
    }
    function fileUrl(path) {
        // As QUrl::fromLocalFile. Documents does not find a file whose "@" is encoded.
        return "file://" + encodeURI(path).replace(/[?#]/g, encodeURIComponent)
    }
    function openLocal(path) {
        if (!Qt.openUrlExternally(fileUrl(path)))
            //% "No app can open this file"
            report(qsTrId("cloudy-open-noapp"))
    }
    function clock(ms) {
        var s = Math.floor(Math.max(0, ms) / 1000) // -1: not known yet
        var m = Math.floor(s / 60)
        s %= 60
        return m + ":" + (s < 10 ? "0" : "") + s
    }
    // The page that shows this kind of file, "" if there is none.
    function viewer(entry) {
        if (entry.isDir) return ""
        if (/^image\//.test(entry.mime) && entry.hasPreview) return "ImagePage.qml"
        if (/^video\//.test(entry.mime)) return "MediaPage.qml"
        if (/^audio\//.test(entry.mime)) return "MusicPage.qml"
        if ((/^text\/(?!vcard|calendar)/.test(entry.mime) || /\/(json|xml|javascript|x-sh|yaml)$/.test(entry.mime))
                && entry.size <= 1000000) return "TextPage.qml"
        return ""
    }
    function isMedia(entry) { return !entry.isDir && /^(image|video)\//.test(entry.mime) }
    // files: the FileModel it came from, if any; the image viewer swipes through its images, and the
    // music player goes on with its music.
    // album: they are photos of an album (see AlbumPage).
    function view(entry, files, album) {
        var page = viewer(entry)
        if (page === "")
            pageStack.push(Qt.resolvedUrl("pages/DetailsPage.qml"), { entry: entry })
        else if (page === "MusicPage.qml") {
            var tracks = files && files.tracks ? files.tracks() : []
            for (var i = 0; i < tracks.length && tracks[i].path !== entry.path;) ++i
            if (i < tracks.length) music.play(tracks, i)
            else music.play([entry], 0)
            pageStack.push(Qt.resolvedUrl("pages/" + page))
        } else if (page === "ImagePage.qml" && files) {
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
    // Shared from another app: ask for the folder as soon as someone is logged in and the PIN is in.
    property var shared: null // what is waiting for that: [{filePath}, or {name, data}]
    function offerShared() {
        var page = pageStack.currentPage
        if (!shared || accounts.state !== "ready" || pageStack.busy || !page || page.isLock)
            return
        var resources = shared
        shared = null
        var picker = pageStack.push(Qt.resolvedUrl("pages/FolderPage.qml"), { upload: true }, PageStackAction.Immediate)
        picker.picked.connect(function(folder) { uploadShared(resources, folder) })
    }
    function uploadShared(resources, folder) {
        var unreadable = 0
        for (var i = 0; i < resources.length; ++i) {
            var resource = resources[i]
            if (resource.filePath) {
                if (!transfers.upload(fileUrl(resource.filePath), folder)) ++unreadable
            } else if (resource.data) { // a contact, or text
                var name = (resource.name || "").replace(/[\/\\]/g, "_").trim()
                         || Qt.formatDateTime(new Date(), "yyyy-MM-dd hh.mm.ss") + ".txt"
                cloud.createFile(app, (folder === "/" ? "" : folder) + "/" + name, resource.data, report)
            }
        }
        if (unreadable > 0)
            //% "Cloudy can't read %n file(s)"
            report(qsTrId("cloudy-share-unreadable", unreadable))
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
    Connections {
        target: pageStack
        onCurrentPageChanged: app.offerShared()
        onBusyChanged: app.offerShared()
    }
    ShareProvider {
        method: "upload" // as in the .desktop file, like the types
        capabilities: ["image/*", "video/*", "audio/*", "application/*", "text/plain", "text/html", "text/csv", "text/markdown",
                       "text/xml", "text/rtf", "text/calendar", "text/vcard", "text/x-vcard", "text/x-vnote"]
        registerName: true
        onTriggered: {
            var list = []
            for (var i = 0; i < resources.length; ++i)
                list.push({ filePath: resources[i].filePath || "", name: resources[i].name || "", data: resources[i].data || "" })
            app.shared = list
            app.activate()
            app.offerShared()
        }
    }
    KeepAlive { enabled: transfers.active }
    MusicPlayer { id: musicPlayer }
    Timer {
        running: cloud.ready
        interval: 5 * 60 * 1000
        repeat: true
        onTriggered: app.checkNotifications()
    }
    Notification { id: notice; appName: "Cloudy"; appIcon: "harbour-cloudy" }
    Notification { id: message; appName: "Cloudy"; appIcon: "harbour-cloudy" }
    Connections {
        target: cloud
        onInfoChanged: if (cloud.capabilities.notifications && app.notifications.length === 0) app.checkNotifications()
        onAccountChanged: app.notifications = []
    }
    Connections {
        target: accounts
        onStateChanged: if (accounts.state === "none" || accounts.state === "ready" || pageStack.depth === 0) { reset(); app.offerShared() }
        onLoggedIn: reset()
        onOpenBrowser: Qt.openUrlExternally(url)
        onCertificateChanged: { // of the current account's server, which the user trusted before
            if (pageStack.busy || !pageStack.currentPage || pageStack.currentPage.isLock) return
            var dialog = pageStack.push(Qt.resolvedUrl("pages/CertificateDialog.qml"), { certificate: certificate })
            dialog.accepted.connect(accounts.reconnect)
        }
    }
    Connections {
        target: transfers
        onFailed: app.report(error)
        //% "Your own file was kept"
        onKeptLocal: app.tell(qsTrId("cloudy-transfer-kept"),
                              //% "From the server: %1"
                              qsTrId("cloudy-transfer-kept-saved").arg(saved.substring(saved.lastIndexOf("/") + 1)))
        //% "Already on the server. See Transfers"
        onConflict: app.tell(qsTrId("cloudy-transfer-conflict"), remote.substring(remote.lastIndexOf("/") + 1))
    }
}
