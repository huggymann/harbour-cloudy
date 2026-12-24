// SPDX-License-Identifier: GPL-3.0-only
// The photos of one album. Their paths are places in the album, not files: everything done with a
// file asks for the file by its id first, and removing one here only takes it out of the album.
import QtQuick 2.6
import Sailfish.Silica 1.0
import harbour.cloudy 1.0
import "../components"

Page {
    id: page

    property string path // "/albums/Name"
    property string name
    readonly property bool own: path.indexOf("/albums/") === 0

    allowedOrientations: Orientation.All

    FileModel {
        id: files
        view: "album"
        path: page.path
        Component.onCompleted: refresh()
    }
    PhotoGrid {
        anchors { fill: parent; bottomMargin: panel.visibleSize }
        clip: panel.expanded
        files: files
        selecting: panel.open
        onOpened: {
            var entry = files.get(row)
            if (app.viewer(entry) !== "ImagePage.qml") {
                app.openId(page, entry.fileId)
                return
            }
            var all = []
            for (var i = 0; i < files.count; ++i)
                all.push(files.get(i))
            app.view(entry, all, true)
        }
        onHeld: if (page.own) { panel.open = true; files.toggleSelected(row) }

        header: PageHeader { title: page.name }
        PullDownMenu {
            busy: files.busy
            MenuItem { text: qsTrId("cloudy-refresh"); onClicked: files.refresh() }
            MenuItem {
                visible: page.own && files.count > 0
                text: qsTrId("cloudy-files-select")
                onClicked: panel.open = true
            }
        }
        ViewPlaceholder {
            enabled: files.count === 0 && !files.busy
            //% "This album is empty"
            text: files.error !== "" ? files.error : qsTrId("cloudy-album-empty")
            //% "Select photos in Media and tap the album button"
            hintText: files.error !== "" || !page.own ? "" : qsTrId("cloudy-album-empty-hint")
        }
        PageBusyIndicator { running: files.busy && files.count === 0 }
    }
    DockedPanel {
        id: panel
        width: parent.width
        height: Theme.itemSizeLarge
        dock: Dock.Bottom
        onOpenChanged: if (!open) files.clearSelection()
        Button {
            anchors.centerIn: parent
            enabled: files.selectedCount > 0
            //% "Remove from album"
            text: qsTrId("cloudy-album-remove") + (enabled ? " (" + files.selectedCount + ")" : "")
            onClicked: {
                var selected = files.selection()
                for (var i = 0; i < selected.length; ++i)
                    cloud.removeFromAlbums(page, selected[i].path, app.report)
                panel.open = false
            }
        }
    }
}
