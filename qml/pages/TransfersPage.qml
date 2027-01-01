// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    SilicaListView {
        anchors.fill: parent
        model: transfers
        header: PageHeader {
            //% "Transfers"
            title: qsTrId("cloudy-menu-transfers")
            description: transfers.paused
                         //% "Waiting for Wi-Fi"
                         ? qsTrId("cloudy-transfers-paused")
                         : transfers.unreachable && transfers.openCount > 0
                           //% "Server not reached. Goes on by itself"
                           ? qsTrId("cloudy-transfers-unreachable") : ""
        }
        PullDownMenu {
            MenuItem {
                //% "Clear finished"
                text: qsTrId("cloudy-transfers-clear")
                onClicked: transfers.clearFinished()
            }
        }
        delegate: ListItem {
            id: item
            readonly property bool problem: model.transferState === "failed" || model.transferState === "conflict"

            contentHeight: Theme.itemSizeMedium
            onClicked: openMenu()
            menu: ContextMenu {
                MenuItem {
                    visible: model.transferState === "conflict"
                    //% "Replace the file on the server"
                    text: qsTrId("cloudy-transfers-replace")
                    onClicked: transfers.resolve(index, "replace")
                }
                MenuItem {
                    visible: model.transferState === "conflict"
                    //% "Keep both"
                    text: qsTrId("cloudy-transfers-both")
                    onClicked: transfers.resolve(index, "both")
                }
                MenuItem {
                    visible: model.transferState === "failed"
                    //% "Try again"
                    text: qsTrId("cloudy-transfers-retry")
                    onClicked: transfers.retry(index)
                }
                MenuItem {
                    visible: model.transferState === "done"
                    //% "Open"
                    text: qsTrId("cloudy-open")
                    onClicked: app.openLocal(model.local)
                }
                MenuItem {
                    text: model.transferState === "done"
                          //% "Remove from list"
                          ? qsTrId("cloudy-transfers-remove") : qsTrId("cloudy-cancel")
                    onClicked: transfers.cancel(index)
                }
            }

            Icon {
                id: icon
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                source: "image://theme/" + (item.problem ? "icon-m-warning"
                                            : model.isUpload ? "icon-m-cloud-upload" : "icon-m-cloud-download")
                highlighted: item.highlighted
            }
            Column {
                anchors {
                    left: icon.right
                    leftMargin: Theme.paddingMedium
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: model.name
                    truncationMode: TruncationMode.Fade
                    highlighted: item.highlighted
                }
                Label {
                    width: parent.width
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: item.problem ? Theme.errorColor : Theme.secondaryColor
                    text: {
                        switch (model.transferState) {
                        case "active": return Format.formatFileSize(model.done) + " / " + Format.formatFileSize(model.size)
                        case "done": return Format.formatFileSize(model.size)
                        case "failed": return model.error
                        //% "This name is taken on the server. Tap to choose"
                        case "conflict": return qsTrId("cloudy-transfers-conflict")
                        //% "Waiting"
                        default: return qsTrId("cloudy-transfers-waiting")
                        }
                    }
                }
            }
            Rectangle {
                anchors.bottom: parent.bottom
                height: Theme.paddingSmall / 2
                width: model.transferState === "active" && model.size > 0 ? parent.width * model.done / model.size : 0
                color: app.accent
            }
        }
        ViewPlaceholder {
            enabled: transfers.count === 0
            //% "No transfers"
            text: qsTrId("cloudy-transfers-none")
        }
        VerticalScrollDecorator {}
    }
}
