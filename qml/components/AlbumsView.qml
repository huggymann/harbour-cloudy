// SPDX-License-Identifier: GPL-3.0-only
// The albums of Nextcloud Photos: to look at, or to choose the one to add photos to.
import QtQuick 2.6
import Sailfish.Silica 1.0

Item {
    id: page

    property Page host // the page this is shown on
    property bool heading: true // no title of its own on the main screen
    property bool picking
    signal picked(string album)
    readonly property bool selecting: false
    readonly property string subtitle: ""
    property var albums: []
    property bool busy: true
    property string error

    function load() {
        busy = true
        cloud.albums(page, function(error, list) {
            busy = false
            page.error = error
            if (!error) albums = page.picking ? list.filter(function(a) { return a.own }) : list
        })
    }
    function choose(album) {
        if (picking) {
            picked(album)
            pageStack.pop(pageStack.previousPage(host))
        }
    }

    Component.onCompleted: load()
    Connections { target: cloud; onFolderChanged: if (path.indexOf("/albums") === 0) later.start() }
    Timer { id: later; interval: 300; onTriggered: page.load() } // once for many photos

    SilicaListView {
        anchors.fill: parent
        model: page.albums
        header: Item {
            width: parent.width
            visible: page.heading
            height: visible ? pageHeader.height : 0
            PageHeader {
                id: pageHeader
                //% "Add to album"
                title: qsTrId("cloudy-album-add")
            }
        }
        PullDownMenu {
            busy: page.busy
            MenuItem { text: qsTrId("cloudy-refresh"); onClicked: page.load() }
            MenuItem {
                //% "New album"
                text: qsTrId("cloudy-album-new")
                onClicked: {
                    var dialog = pageStack.push(Qt.resolvedUrl("../pages/NameDialog.qml"), { title: text })
                    dialog.accepted.connect(function() { cloud.createAlbum(page, dialog.name, app.report) })
                }
            }
        }
        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeLarge
            menu: modelData.own && !page.picking ? albumMenu : null
            onClicked: page.picking ? page.choose(modelData.path)
                                    : pageStack.push(Qt.resolvedUrl("../pages/AlbumPage.qml"), { path: modelData.path, name: modelData.name })

            function removeAlbum() {
                var path = modelData.path
                //% "Deleting the album. Its photos stay in your files"
                remorseAction(qsTrId("cloudy-album-deleting"), function() { cloud.removeFromAlbums(page, path, app.report) })
            }

            FileIcon {
                id: icon
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.itemSizeMedium
                height: width
                entry: ({ fileId: modelData.photo, etag: "", hasPreview: modelData.photo !== "", isDir: false, mime: "image/jpeg" })
            }
            Column {
                anchors {
                    left: icon.right
                    leftMargin: Theme.paddingLarge
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: modelData.name
                    truncationMode: TruncationMode.Fade
                    highlighted: item.highlighted
                }
                Label {
                    //% "%n photo(s)"
                    text: qsTrId("cloudy-album-count", modelData.count)
                          + (modelData.own ? "" : " · " + qsTrId("cloudy-shared-with"))
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
            }
            Component {
                id: albumMenu
                ContextMenu {
                    MenuItem {
                        text: qsTrId("cloudy-files-rename")
                        onClicked: {
                            var path = modelData.path
                            var dialog = pageStack.push(Qt.resolvedUrl("../pages/NameDialog.qml"), { title: text, name: modelData.name })
                            dialog.accepted.connect(function() {
                                if ("/albums/" + dialog.name !== path)
                                    cloud.renameAlbum(page, path, dialog.name, app.report)
                            })
                        }
                    }
                    MenuItem {
                        //% "Delete album"
                        text: qsTrId("cloudy-album-delete")
                        onClicked: item.removeAlbum()
                    }
                }
            }
        }
        ViewPlaceholder {
            enabled: page.albums.length === 0 && !page.busy
            //% "No albums"
            text: page.error !== "" ? page.error : qsTrId("cloudy-album-none")
            //% "Pull down to create one"
            hintText: page.error !== "" ? "" : qsTrId("cloudy-album-none-hint")
        }
        PageBusyIndicator { running: page.busy && page.albums.length === 0 }
        VerticalScrollDecorator {}
    }
}
