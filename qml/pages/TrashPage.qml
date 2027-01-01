// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0
import harbour.cloudy 1.0
import "../components"

Page {
    id: page
    FileModel { id: trash; view: "trash"; Component.onCompleted: refresh() }

    SilicaListView {
        anchors.fill: parent
        model: trash
        header: PageHeader { title: qsTrId("cloudy-menu-trash") }
        PullDownMenu {
            busy: trash.busy
            MenuItem {
                visible: trash.count > 0
                //% "Empty the bin"
                text: qsTrId("cloudy-trash-empty")
                //% "Deleting everything for good"
                onClicked: Remorse.popupAction(page, qsTrId("cloudy-trash-emptying"),
                                               function() { cloud.removeFromTrash(page, "", app.report) })
            }
            MenuItem { text: qsTrId("cloudy-refresh"); onClicked: trash.refresh() }
        }
        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeMedium
            onClicked: openMenu()
            menu: ContextMenu {
                MenuItem {
                    //% "Restore"
                    text: qsTrId("cloudy-trash-restore")
                    onClicked: cloud.restore(page, model.entry.path, model.entry.originalPath, app.report)
                }
                MenuItem {
                    //% "Delete for good"
                    text: qsTrId("cloudy-trash-delete")
                    onClicked: {
                        var path = model.entry.path
                        item.remorseAction(qsTrId("cloudy-files-deleting"),
                                           function() { cloud.removeFromTrash(page, path, app.report) })
                    }
                }
            }
            FileItem { anchors.fill: parent; entry: model.entry; showFolder: true; highlighted: item.highlighted }
        }
        ViewPlaceholder {
            enabled: trash.count === 0 && !trash.busy
            //% "The bin is empty"
            text: trash.error !== "" ? trash.error : qsTrId("cloudy-trash-none")
        }
        VerticalScrollDecorator {}
    }
}
