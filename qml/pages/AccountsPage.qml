// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    SilicaListView {
        anchors.fill: parent
        model: accounts.list
        header: PageHeader {
            //% "Accounts"
            title: qsTrId("cloudy-accounts-title")
        }
        PullDownMenu {
            MenuItem {
                //% "Add account"
                text: qsTrId("cloudy-accounts-add")
                onClicked: pageStack.push(Qt.resolvedUrl("LoginPage.qml"))
            }
        }
        delegate: ListItem {
            id: item
            readonly property bool current: modelData.id === accounts.current
            contentHeight: Theme.itemSizeLarge
            onClicked: accounts.use(modelData.id)
            menu: ContextMenu {
                MenuItem {
                    //% "Log out"
                    text: qsTrId("cloudy-accounts-remove")
                    onClicked: {
                        var id = modelData.id
                        //% "Logging out"
                        item.remorseAction(qsTrId("cloudy-accounts-removing"), function() { accounts.remove(id) })
                    }
                }
            }
            Avatar {
                id: avatar
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                user: item.current ? modelData.user : "" // pictures need that account's login
                name: modelData.name
            }
            Column {
                anchors {
                    left: avatar.right
                    leftMargin: Theme.paddingLarge
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: modelData.name
                    highlighted: item.highlighted || item.current
                    truncationMode: TruncationMode.Fade
                }
                Label {
                    width: parent.width
                    text: modelData.server
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                    truncationMode: TruncationMode.Fade
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
