// SPDX-License-Identifier: GPL-3.0-only
// Choose a folder to move, copy or upload to.
import QtQuick 2.6
import Sailfish.Silica 1.0
import harbour.cloudy 1.0
import "../components"

Page {
    id: page

    property string path: "/"
    property bool move
    property bool upload
    property string heading // for other uses than moving and copying
    property Page first: page // the one that emits picked
    signal picked(string folder)

    FileModel {
        id: folders
        path: page.path
        foldersOnly: true
        Component.onCompleted: refresh()
    }
    SilicaListView {
        id: list
        anchors.fill: parent
        model: folders
        PullDownMenu {
            visible: folders.canCreate
            MenuItem {
                //% "New folder"
                text: qsTrId("cloudy-files-newfolder")
                onClicked: {
                    var dialog = pageStack.push(Qt.resolvedUrl("NameDialog.qml"), { title: text })
                    dialog.accepted.connect(function() {
                        cloud.createFolder(page, (page.path === "/" ? "" : page.path) + "/" + dialog.name, app.report)
                    })
                }
            }
        }
        header: Column {
            width: parent.width
            onHeightChanged: if (list.contentY <= 0) list.positionViewAtBeginning() // see FilesView
            PageHeader {
                title: page.heading !== "" ? page.heading
                       //% "Upload to"
                       : page.upload ? qsTrId("cloudy-folder-upload")
                       : page.move
                       //% "Move to"
                       ? qsTrId("cloudy-folder-move")
                       //% "Copy to"
                       : qsTrId("cloudy-folder-copy")
                description: (page.upload ? cloud.displayName + " · " : "") + page.path
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                enabled: folders.canCreate || page.heading !== ""
                //% "Use this folder"
                text: qsTrId("cloudy-folder-use")
                onClicked: {
                    var before = pageStack.previousPage(page.first)
                    page.first.picked(page.path)
                    pageStack.pop(before)
                }
            }
            Item { width: 1; height: Theme.paddingLarge }
        }
        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeMedium
            onClicked: pageStack.push(Qt.resolvedUrl("FolderPage.qml"),
                                      { path: model.entry.path, move: page.move, upload: page.upload, heading: page.heading, first: page.first })
            FileItem { anchors.fill: parent; entry: model.entry; highlighted: item.highlighted }
        }
        ViewPlaceholder {
            enabled: folders.count === 0 && !folders.busy
            text: folders.error
            //% "No folders in here"
            hintText: folders.error === "" ? qsTrId("cloudy-folder-empty") : ""
        }
        VerticalScrollDecorator {}
    }
}
