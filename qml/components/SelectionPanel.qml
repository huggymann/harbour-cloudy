// SPDX-License-Identifier: GPL-3.0-only
// What can be done with the selected files of a list; docked at the bottom while selecting.
import QtQuick 2.6
import Sailfish.Silica 1.0

DockedPanel {
    id: panel

    property Page page
    property var files // the FileModel
    property bool selecting
    readonly property bool some: files.selectedCount > 0
    readonly property real buttonWidth: (width - Theme.itemSizeExtraSmall) / (album.visible ? 7 : 6)

    function each(operation) {
        var selected = files.selection()
        for (var i = 0; i < selected.length; ++i)
            operation(selected[i])
        selecting = false
    }
    function pickFolder(move) {
        var selected = files.selection()
        var picker = pageStack.push(Qt.resolvedUrl("../pages/FolderPage.qml"), { move: move })
        picker.picked.connect(function(folder) {
            for (var i = 0; i < selected.length; ++i) {
                var to = (folder === "/" ? "" : folder) + "/" + selected[i].name
                if (move) cloud.move(page, selected[i].path, to, app.report)
                else cloud.copy(page, selected[i].path, to, app.report)
            }
            panel.selecting = false
        })
    }
    function pickAlbum() {
        var photos = files.selection().filter(app.isMedia)
        if (photos.length === 0) {
            //% "Only photos and videos can be in an album"
            app.report(qsTrId("cloudy-album-onlymedia"))
            return
        }
        var picker = pageStack.push(Qt.resolvedUrl("../pages/AlbumsPage.qml"), { picking: true })
        picker.picked.connect(function(album) {
            for (var i = 0; i < photos.length; ++i)
                cloud.addToAlbum(page, photos[i].path, album, app.report)
            panel.selecting = false
        })
    }

    width: parent.width
    height: Theme.itemSizeLarge
    dock: Dock.Bottom
    onSelectingChanged: open = selecting
    onOpenChanged: if (!open) { selecting = false; files.clearSelection() }

    Row {
        height: parent.height

        Label {
            width: Theme.itemSizeExtraSmall
            anchors.verticalCenter: parent.verticalCenter
            horizontalAlignment: Text.AlignRight
            text: panel.files.selectedCount
            color: Theme.highlightColor
        }
        IconButton {
            width: panel.buttonWidth
            anchors.verticalCenter: parent.verticalCenter
            icon.source: "image://theme/icon-m-select-all"
            onClicked: panel.files.selectAll()
        }
        IconButton {
            width: panel.buttonWidth
            anchors.verticalCenter: parent.verticalCenter
            icon.source: "image://theme/icon-m-favorite"
            enabled: panel.some
            onClicked: panel.each(function(e) { cloud.setFavorite(page, e.path, true, app.report) })
        }
        IconButton {
            id: album
            width: panel.buttonWidth
            anchors.verticalCenter: parent.verticalCenter
            visible: cloud.apps.indexOf("photos") >= 0
            icon.source: "image://theme/icon-m-media-albums"
            enabled: panel.some
            onClicked: panel.pickAlbum()
        }
        IconButton {
            width: panel.buttonWidth
            anchors.verticalCenter: parent.verticalCenter
            icon.source: "image://theme/icon-m-cloud-download"
            enabled: panel.some
            onClicked: panel.each(function(e) { transfers.download(e) })
        }
        IconButton {
            width: panel.buttonWidth
            anchors.verticalCenter: parent.verticalCenter
            icon.source: "image://theme/icon-m-clipboard"
            enabled: panel.some
            onClicked: panel.pickFolder(false)
        }
        IconButton {
            width: panel.buttonWidth
            anchors.verticalCenter: parent.verticalCenter
            icon.source: "image://theme/icon-m-file-folder"
            enabled: panel.some
            onClicked: panel.pickFolder(true)
        }
        IconButton {
            width: panel.buttonWidth
            anchors.verticalCenter: parent.verticalCenter
            icon.source: "image://theme/icon-m-delete"
            enabled: panel.some
            onClicked: {
                var selected = panel.files.selection()
                //% "Deleting %n item(s)"
                Remorse.popupAction(page, qsTrId("cloudy-files-deleting-n", selected.length), function() {
                    for (var i = 0; i < selected.length; ++i)
                        cloud.remove(page, selected[i].path, app.report)
                })
                panel.selecting = false
            }
        }
    }
}
