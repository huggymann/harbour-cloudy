// SPDX-License-Identifier: GPL-3.0-only
// All photos and videos, newest first; of the whole account or of one folder.
import QtQuick 2.6
import Sailfish.Silica 1.0
import harbour.cloudy 1.0
import "../components"

Page {
    id: page

    property string kind: "media" // or "image", "video"
    property string path: "/"

    allowedOrientations: Orientation.All

    function show(kind, path) {
        page.kind = kind
        page.path = path
        files.refresh()
    }

    FileModel {
        id: files
        view: page.kind
        path: page.path
        limit: 500
        Component.onCompleted: refresh()
    }
    PhotoGrid {
        id: grid
        anchors { fill: parent; bottomMargin: panel.visibleSize }
        clip: panel.expanded
        files: files
        selecting: panel.selecting
        onOpened: {
            var all = []
            for (var i = 0; i < files.count; ++i)
                all.push(files.get(i))
            app.view(all[row], all)
        }
        onHeld: { panel.selecting = true; files.toggleSelected(row) }
        // More of them when the end comes into view.
        onAtYEndChanged: if (atYEnd && files.count >= files.limit && !files.busy) { files.limit += 1000; files.refresh() }

        header: PageHeader {
            title: page.kind === "image" ? qsTrId("cloudy-upload-photos")
                 : page.kind === "video" ? qsTrId("cloudy-upload-videos") : qsTrId("cloudy-menu-media")
            description: page.path === "/" ? "" : page.path
        }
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
                    var picker = pageStack.push(Qt.resolvedUrl("FolderPage.qml"), { heading: text })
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
    SelectionPanel { id: panel; page: page; files: files }
}
