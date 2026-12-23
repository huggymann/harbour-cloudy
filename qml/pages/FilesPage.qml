// SPDX-License-Identifier: GPL-3.0-only
// A folder, or one of the views across folders (favourites, recent, media).
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import harbour.cloudy 1.0
import "../components"

Page {
    id: page

    property string path: "/"
    property string view: "files"
    property string title
    readonly property bool isRoot: view === "files" && path === "/"
    readonly property bool grid: settings.grid || view === "media"
    property bool selecting

    function open(entry) {
        if (entry.isDir) {
            if (entry.encrypted)
                //% "This folder is end-to-end encrypted. Cloudy can't open it"
                app.report(qsTrId("cloudy-files-encrypted"))
            else
                pageStack.push(Qt.resolvedUrl("FilesPage.qml"), { path: entry.path, title: entry.name })
        } else {
            var all = []
            for (var i = 0; i < files.count; ++i)
                all.push(files.get(i))
            app.view(entry, all)
        }
    }
    function pick(picker) {
        var folder = path
        var dialog = pageStack.push(picker)
        dialog.accepted.connect(function() {
            for (var i = 0; i < dialog.selectedContent.count; ++i)
                transfers.upload(dialog.selectedContent.get(i).url, folder)
        })
    }
    function askName(title, text, accepted) {
        var dialog = pageStack.push(Qt.resolvedUrl("NameDialog.qml"), { title: title, name: text })
        dialog.accepted.connect(function() { accepted(dialog.name) })
    }
    function target(name) {
        return (path === "/" ? "" : path) + "/" + name
    }

    onStatusChanged: {
        if (status === PageStatus.Active && !pageStack.nextPage(page) && isRoot)
            pageStack.pushAttached(Qt.resolvedUrl("MenuPage.qml"))
    }

    FileModel {
        id: files
        view: page.view
        path: page.path
        Component.onCompleted: refresh()
    }

    SilicaGridView {
        id: list

        readonly property int columns: page.grid ? Math.max(3, Math.floor(page.width / (Theme.itemSizeHuge * 1.3))) : 1

        anchors { fill: parent; bottomMargin: panel.visibleSize }
        clip: panel.expanded
        model: files
        cellWidth: width / columns
        cellHeight: page.grid ? cellWidth : Theme.itemSizeMedium

        header: PageHeader {
            title: page.title !== "" ? page.title
                   //% "Files"
                   : qsTrId("cloudy-files-title")
            description: page.isRoot ? cloud.displayName : ""
        }

        PullDownMenu {
            busy: files.busy
            MenuItem {
                visible: files.canCreate
                //% "New text file"
                text: qsTrId("cloudy-files-newfile")
                onClicked: page.askName(text, ".txt", function(name) {
                    cloud.createFile(page, page.target(name), "", app.report)
                })
            }
            MenuItem {
                visible: files.canCreate
                //% "New folder"
                text: qsTrId("cloudy-files-newfolder")
                onClicked: page.askName(text, "", function(name) {
                    cloud.createFolder(page, page.target(name), app.report)
                })
            }
            MenuItem {
                visible: files.canCreate
                //% "Upload"
                text: qsTrId("cloudy-files-upload")
                onClicked: pageStack.push(uploadKinds)
            }
            MenuItem {
                visible: files.count > 0
                //% "Select"
                text: qsTrId("cloudy-files-select")
                onClicked: page.selecting = true
            }
            MenuItem {
                //% "Refresh"
                text: qsTrId("cloudy-refresh")
                onClicked: files.refresh()
            }
        }

        delegate: ListItem {
            id: item

            width: list.cellWidth
            contentHeight: list.cellHeight
            highlighted: down || model.selected || menuOpen
            menu: page.selecting || page.grid ? null : contextMenu
            onClicked: page.selecting ? files.toggleSelected(index) : page.open(model.entry)
            onPressAndHold: {
                if (page.grid && !page.selecting) {
                    page.selecting = true
                    files.toggleSelected(index)
                }
            }

            function removeEntry() {
                var path = model.entry.path
                //% "Deleting"
                remorseAction(qsTrId("cloudy-files-deleting"), function() { cloud.remove(page, path, app.report) })
            }

            FileItem {
                anchors.fill: parent
                entry: model.entry
                grid: page.grid
                showFolder: page.view !== "files"
                highlighted: item.highlighted
            }

            Component {
                id: contextMenu
                ContextMenu {
                    MenuItem {
                        text: model.entry.favorite
                              //% "Remove from favourites"
                              ? qsTrId("cloudy-files-unfavorite")
                              //% "Add to favourites"
                              : qsTrId("cloudy-files-favorite")
                        onClicked: cloud.setFavorite(page, model.entry.path, !model.entry.favorite, app.report)
                    }
                    MenuItem {
                        //% "Share"
                        text: qsTrId("cloudy-files-share")
                        visible: model.entry.permissions.indexOf("R") >= 0
                        onClicked: pageStack.push(Qt.resolvedUrl("SharePage.qml"), { entry: model.entry })
                    }
                    MenuItem {
                        //% "Details"
                        text: qsTrId("cloudy-files-details")
                        onClicked: pageStack.push(Qt.resolvedUrl("DetailsPage.qml"), { entry: model.entry })
                    }
                    MenuItem {
                        visible: model.entry.permissions.indexOf("N") >= 0
                        //% "Rename"
                        text: qsTrId("cloudy-files-rename")
                        onClicked: {
                            var from = model.entry.path
                            page.askName(text, model.entry.name, function(name) {
                                cloud.move(page, from, from.substring(0, from.lastIndexOf("/") + 1) + name, app.report)
                            })
                        }
                    }
                    MenuItem {
                        visible: model.entry.permissions.indexOf("D") >= 0
                        //% "Delete"
                        text: qsTrId("cloudy-files-delete")
                        onClicked: item.removeEntry()
                    }
                }
            }
        }

        ViewPlaceholder {
            enabled: files.count === 0 && !files.busy
            text: files.error !== "" ? files.error
                  : accounts.state === "locked"
                    //% "Please log in again"
                    ? qsTrId("cloudy-files-locked")
                    //% "Nothing here yet"
                    : qsTrId("cloudy-files-empty")
        }
        PageBusyIndicator { running: files.busy && files.count === 0 }
        VerticalScrollDecorator {}
    }

    Component {
        id: uploadKinds
        Page {
            Column {
                width: parent.width
                PageHeader { title: qsTrId("cloudy-files-upload"); description: page.path }
                Repeater {
                    model: [
                        //% "Photos"
                        { icon: "image", text: qsTrId("cloudy-upload-photos"), picker: "Sailfish.Pickers.MultiImagePickerDialog" },
                        //% "Videos"
                        { icon: "video", text: qsTrId("cloudy-upload-videos"), picker: "Sailfish.Pickers.MultiVideoPickerDialog" },
                        //% "Music"
                        { icon: "music", text: qsTrId("cloudy-upload-music"), picker: "Sailfish.Pickers.MultiMusicPickerDialog" },
                        //% "Documents"
                        { icon: "document", text: qsTrId("cloudy-upload-documents"), picker: "Sailfish.Pickers.MultiDocumentPickerDialog" },
                        //% "Any files"
                        { icon: "file-folder", text: qsTrId("cloudy-upload-files"), picker: "Sailfish.Pickers.MultiFilePickerDialog" }
                    ]
                    MenuEntry {
                        icon: "image://theme/icon-m-" + modelData.icon
                        text: modelData.text
                        onClicked: page.pick(modelData.picker)
                    }
                }
            }
        }
    }

    DockedPanel {
        id: panel
        width: parent.width
        height: Theme.itemSizeLarge
        dock: Dock.Bottom
        open: page.selecting
        onOpenChanged: if (!open) { page.selecting = false; files.clearSelection() }

        Row {
            anchors.centerIn: parent
            spacing: Theme.paddingMedium

            function each(operation) {
                var selected = files.selection()
                for (var i = 0; i < selected.length; ++i)
                    operation(selected[i])
                page.selecting = false
            }
            function pickFolder(move) {
                var selected = files.selection()
                var picker = pageStack.push(Qt.resolvedUrl("FolderPage.qml"), { move: move })
                picker.picked.connect(function(folder) {
                    for (var i = 0; i < selected.length; ++i) {
                        var to = (folder === "/" ? "" : folder) + "/" + selected[i].name
                        if (move) cloud.move(page, selected[i].path, to, app.report)
                        else cloud.copy(page, selected[i].path, to, app.report)
                    }
                    page.selecting = false
                })
            }

            id: actions
            Label {
                anchors.verticalCenter: parent.verticalCenter
                text: files.selectedCount
                color: Theme.highlightColor
            }
            IconButton {
                icon.source: "image://theme/icon-m-select-all"
                onClicked: files.selectAll()
            }
            IconButton {
                icon.source: "image://theme/icon-m-favorite"
                enabled: files.selectedCount > 0
                onClicked: actions.each(function(e) { cloud.setFavorite(page, e.path, true, app.report) })
            }
            IconButton {
                icon.source: "image://theme/icon-m-cloud-download"
                enabled: files.selectedCount > 0
                onClicked: actions.each(function(e) { transfers.download(e) })
            }
            IconButton {
                icon.source: "image://theme/icon-m-clipboard"
                enabled: files.selectedCount > 0
                onClicked: actions.pickFolder(false)
            }
            IconButton {
                icon.source: "image://theme/icon-m-file-folder"
                enabled: files.selectedCount > 0
                onClicked: actions.pickFolder(true)
            }
            IconButton {
                icon.source: "image://theme/icon-m-delete"
                enabled: files.selectedCount > 0
                onClicked: {
                    var selected = files.selection()
                    //% "Deleting %n item(s)"
                    Remorse.popupAction(page, qsTrId("cloudy-files-deleting-n", selected.length), function() {
                        for (var i = 0; i < selected.length; ++i)
                            cloud.remove(page, selected[i].path, app.report)
                    })
                    page.selecting = false
                }
            }
        }
    }
}
