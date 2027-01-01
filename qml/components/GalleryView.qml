// SPDX-License-Identifier: GPL-3.0-only
// All photos and videos, newest first; of the whole account or of one folder.
import QtQuick 2.6
import Sailfish.Silica 1.0
import harbour.cloudy 1.0

Item {
    id: page

    property Page host // the page this is shown on
    property bool heading
    property string kind: "media" // or "image", "video"
    property string path: "/"

    readonly property bool selecting: panel.selecting
    readonly property string subtitle: {
        var parts = []
        if (kind === "image") parts.push(qsTrId("cloudy-gallery-photos"))
        if (kind === "video") parts.push(qsTrId("cloudy-gallery-videos"))
        if (path !== "/") parts.push(path)
        return parts.join(" · ")
    }

    function show(kind, path) {
        page.kind = kind
        page.path = path
        files.refresh()
    }

    // More of them when the end comes into view.
    function loadMore() {
        if (grid.atYEnd && files.more && !files.busy) {
            files.limit += 1000
            files.refresh()
        }
    }

    FileModel {
        id: files
        view: page.kind
        path: page.path
        limit: 500
        Component.onCompleted: refresh()
        onStateChanged: if (error === "" && more) stillAtEnd.restart()
    }
    // Few of them to see, because most are hidden: there is no end to scroll to. The grid needs a
    // moment to know where its end is.
    Timer { id: stillAtEnd; interval: 300; onTriggered: page.loadMore() }
    PhotoGrid {
        id: grid
        anchors { fill: parent; bottomMargin: panel.visibleSize }
        clip: panel.expanded
        files: files
        selecting: panel.selecting
        onOpened: app.view(files.get(row), files)
        onHeld: { panel.selecting = true; files.toggleSelected(row) }
        onAtYEndChanged: page.loadMore()

        PullDownMenu {
            busy: files.busy
            MenuItem {
                text: page.path === "/"
                      //% "Only one folder"
                      ? qsTrId("cloudy-gallery-folder")
                      //% "All folders"
                      : qsTrId("cloudy-gallery-everywhere")
                onClicked: {
                    if (page.path !== "/") {
                        page.show(page.kind, "/")
                        return
                    }
                    var picker = pageStack.push(Qt.resolvedUrl("../pages/FolderPage.qml"), { heading: text })
                    picker.picked.connect(function(folder) { page.show(page.kind, folder) })
                }
            }
            MenuItem {
                visible: page.kind !== "video"
                //% "Only videos"
                text: qsTrId("cloudy-gallery-videos")
                onClicked: page.show("video", page.path)
            }
            MenuItem {
                visible: page.kind !== "image"
                //% "Only photos"
                text: qsTrId("cloudy-gallery-photos")
                onClicked: page.show("image", page.path)
            }
            MenuItem {
                visible: page.kind !== "media"
                //% "Photos and videos"
                text: qsTrId("cloudy-gallery-both")
                onClicked: page.show("media", page.path)
            }
            MenuItem {
                visible: files.count > 0
                text: qsTrId("cloudy-files-select")
                onClicked: panel.selecting = true
            }
        }
        ViewPlaceholder {
            enabled: files.count === 0 && !files.busy
            text: files.error !== "" ? files.error : qsTrId("cloudy-files-empty")
        }
        PageBusyIndicator { running: files.busy && files.count === 0 }
    }
    SelectionPanel { id: panel; page: page.host; files: files }
}
