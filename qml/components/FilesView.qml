// SPDX-License-Identifier: GPL-3.0-only
// A folder, or one of the views across folders (favourites, recent, personal, team folders).
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import harbour.cloudy 1.0

Item {
    id: page

    property Page host // the page this is shown on
    property bool heading: true // no title of its own on the main screen
    property string path: "/"
    property string view: "files"
    property string title
    readonly property bool selecting: panel.selecting
    readonly property string subtitle: ""
    readonly property bool grid: settings.grid

    function open(entry) {
        if (entry.isDir) {
            if (entry.encrypted)
                //% "End-to-end encrypted. Cloudy can't open it"
                app.report(qsTrId("cloudy-files-encrypted"))
            else
                pageStack.push(Qt.resolvedUrl("../pages/FilesPage.qml"), { path: entry.path, title: entry.name })
        } else {
            app.view(entry, files)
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
        var dialog = pageStack.push(Qt.resolvedUrl("../pages/NameDialog.qml"), { title: title, name: text })
        dialog.accepted.connect(function() { accepted(dialog.name) })
    }
    function target(name) {
        return (path === "/" ? "" : path) + "/" + name
    }

    FileModel {
        id: files
        view: page.view
        path: page.path
        limit: page.view === "audio" ? 2000 : 100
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

        header: Item {
            width: list.width
            // PageHeader has a property "page" of its own, which would hide the id in its bindings.
            readonly property string title: page.title
            visible: page.heading
            height: visible ? pageHeader.height : 0
            // A list from the cache is there before the title has its height, and would hide it.
            onHeightChanged: if (list.contentY <= 0) list.positionViewAtBeginning()
            PageHeader { id: pageHeader; title: parent.title }
        }

        PullDownMenu {
            busy: files.busy
            MenuItem {
                visible: files.canCreate
                //% "New"
                text: qsTrId("cloudy-files-new")
                onClicked: {
                    var dialog = pageStack.push(Qt.resolvedUrl("../pages/NameDialog.qml"), { title: text, choice: true })
                    dialog.accepted.connect(function() {
                        if (dialog.textFile)
                            cloud.createFile(page, page.target(dialog.name), "", app.report)
                        else
                            cloud.createFolder(page, page.target(dialog.name), app.report)
                    })
                }
            }
            MenuItem {
                visible: files.canCreate
                //% "Upload"
                text: qsTrId("cloudy-files-upload")
                onClicked: pageStack.push(uploadKinds)
            }
            MenuItem {
                visible: files.count > 0 && page.view !== "team"
                //% "Select"
                text: qsTrId("cloudy-files-select")
                onClicked: panel.selecting = true
            }
            MenuItem {
                //% "Refresh"
                text: qsTrId("cloudy-refresh")
                onClicked: files.refresh()
            }
        }

        // GridItem moves the rows below out of the way of an open menu; ListItem would cover them.
        delegate: GridItem {
            id: item

            width: list.cellWidth
            contentHeight: list.cellHeight
            highlighted: down || model.selected || menuOpen
            menu: panel.selecting || page.grid ? null : contextMenu
            onClicked: panel.selecting ? files.toggleSelected(index) : page.open(model.entry)
            onPressAndHold: {
                if (page.grid && !panel.selecting && page.view !== "team") {
                    panel.selecting = true
                    files.toggleSelected(index)
                }
            }

            function removeEntry() {
                var path = model.entry.path
                remorseAction(model.entry.received
                              //% "Leaving the share"
                              ? qsTrId("cloudy-share-leaving")
                              //% "Deleting"
                              : qsTrId("cloudy-files-deleting"), function() { cloud.remove(page, path, app.report) })
            }

            FileItem {
                anchors.fill: parent
                entry: model.entry
                grid: page.grid
                showFolder: page.view !== "files" && page.view !== "personal" && page.view !== "team"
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
                        onClicked: pageStack.push(Qt.resolvedUrl("../pages/SharePage.qml"), { entry: model.entry })
                    }
                    MenuItem {
                        //% "Details"
                        text: qsTrId("cloudy-files-details")
                        onClicked: pageStack.push(Qt.resolvedUrl("../pages/DetailsPage.qml"), { entry: model.entry })
                    }
                    MenuItem {
                        visible: model.entry.permissions.indexOf("N") >= 0
                        //% "Rename"
                        text: qsTrId("cloudy-files-rename")
                        onClicked: {
                            var from = model.entry.path
                            page.askName(text, model.entry.name, function(name) {
                                if (name !== from.substring(from.lastIndexOf("/") + 1))
                                    cloud.move(page, from, from.substring(0, from.lastIndexOf("/") + 1) + name, app.report)
                            })
                        }
                    }
                    MenuItem {
                        visible: model.entry.permissions.indexOf("D") >= 0
                        text: model.entry.received
                              //% "Leave this share"
                              ? qsTrId("cloudy-share-leave")
                              //% "Delete"
                              : qsTrId("cloudy-files-delete")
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

    SelectionPanel { id: panel; page: page.host; files: files }
}
