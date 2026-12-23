// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0

ApplicationWindow {
    id: app

    // The server's colour, made readable on the ambience.
    readonly property color accent: Theme.highlightFromColor(cloud.color, Theme.colorScheme)

    function reset() {
        if (accounts.state === "none")
            pageStack.replaceAbove(null, Qt.resolvedUrl("pages/LoginPage.qml"), {}, PageStackAction.Immediate)
        else
            pageStack.replaceAbove(null, Qt.resolvedUrl("pages/FilesPage.qml"), {}, PageStackAction.Immediate)
        if (devPage !== "" && accounts.state === "ready") {
            var dev = devPage.split(" ") // Page.qml {"property":"value"}
            pageStack.push(Qt.resolvedUrl("pages/" + dev[0]), dev[1] ? JSON.parse(dev[1]) : {}, PageStackAction.Immediate)
        }
    }
    // Shows a server error; use as the callback of file operations.
    function report(error) {
        if (error)
            Notices.show(error, Notice.Long, Notice.Center)
    }

    allowedOrientations: defaultAllowedOrientations
    cover: Qt.resolvedUrl("cover/CoverPage.qml")
    Component.onCompleted: if (accounts.state !== "starting") reset()

    Connections {
        target: accounts
        onStateChanged: if (accounts.state === "none" || accounts.state === "ready" || pageStack.depth === 0) reset()
        onLoggedIn: reset()
        onOpenBrowser: Qt.openUrlExternally(url)
    }
}
