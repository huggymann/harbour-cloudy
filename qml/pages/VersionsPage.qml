// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    property var entry
    property var versions: []
    property bool busy: true

    function load() {
        cloud.versions(page, entry.fileId, function(error, data) {
            busy = false
            app.report(error)
            if (!error) versions = data
        })
    }
    Component.onCompleted: load()

    SilicaListView {
        anchors.fill: parent
        model: page.versions
        header: PageHeader {
            //% "Versions"
            title: qsTrId("cloudy-versions-title")
            description: page.entry.name
        }
        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeSmall
            onClicked: openMenu()
            menu: ContextMenu {
                MenuItem {
                    //% "Restore this version"
                    text: qsTrId("cloudy-versions-restore")
                    onClicked: cloud.restoreVersion(page, page.entry.fileId, modelData.id, page.entry.path, function(error) {
                        app.report(error)
                        page.load()
                    })
                }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                truncationMode: TruncationMode.Fade
                highlighted: item.highlighted
                text: Format.formatDate(modelData.date, Formatter.DateMedium) + " "
                      + Format.formatDate(modelData.date, Formatter.TimeValue) + " · " + Format.formatFileSize(modelData.size)
            }
        }
        ViewPlaceholder {
            enabled: page.versions.length === 0 && !page.busy
            //% "No earlier versions"
            text: qsTrId("cloudy-versions-none")
        }
        VerticalScrollDecorator {}
    }
}
