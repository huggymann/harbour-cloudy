// SPDX-License-Identifier: GPL-3.0-only
// Everything that has no place of its own on the main screen, in the order of the Android app's
// drawer, with the account on top.
import QtQuick 2.6
import Sailfish.Silica 1.0

Item {
    id: page

    property Page host // the page this is shown on
    property bool heading
    readonly property bool selecting: false
    readonly property string subtitle: ""
    function show(view, title) {
        pageStack.push(Qt.resolvedUrl("../pages/FilesPage.qml"), { view: view, title: title })
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width

            ListItem {
                contentHeight: Theme.itemSizeLarge
                onClicked: pageStack.push(Qt.resolvedUrl("../pages/AccountsPage.qml"))
                Avatar {
                    id: avatar
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    user: cloud.user
                    name: cloud.displayName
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
                        text: cloud.displayName
                        truncationMode: TruncationMode.Fade
                    }
                    Label {
                        width: parent.width
                        text: cloud.server.replace(/^https?:\/\//, "")
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.secondaryColor
                        truncationMode: TruncationMode.Fade
                    }
                }
            }
            ProgressBar {
                width: parent.width
                visible: cloud.quotaTotal > 0
                value: visible ? cloud.quotaUsed / cloud.quotaTotal : 0
                //% "%1 of %2 used"
                label: qsTrId("cloudy-menu-quota").arg(Format.formatFileSize(cloud.quotaUsed))
                                                  .arg(Format.formatFileSize(cloud.quotaTotal))
            }
            MenuEntry {
                icon: "image://theme/icon-m-file-folder"
                //% "Personal files"
                text: qsTrId("cloudy-menu-personal")
                onClicked: page.show("personal", text)
            }
            MenuEntry {
                icon: "image://theme/icon-m-people"
                //% "Team folders"
                text: qsTrId("cloudy-menu-team")
                visible: !!cloud.capabilities.groupfolders && !!cloud.capabilities.groupfolders.hasGroupFolders
                onClicked: page.show("team", text)
            }
            MenuEntry {
                icon: "image://theme/icon-m-favorite"
                //% "Favourites"
                text: qsTrId("cloudy-menu-favorites")
                onClicked: page.show("favorites", text)
            }
            MenuEntry {
                icon: "image://theme/icon-m-share"
                //% "Shared"
                text: qsTrId("cloudy-menu-shared")
                onClicked: pageStack.push(Qt.resolvedUrl("../pages/SharedPage.qml"))
            }
            MenuEntry {
                icon: "image://theme/icon-m-history"
                //% "Recent"
                text: qsTrId("cloudy-menu-recent")
                onClicked: page.show("recent", text)
            }
            MenuEntry {
                icon: "image://theme/icon-m-notifications"
                //% "Activity"
                text: qsTrId("cloudy-menu-activity") + (app.notifications.length ? " (" + app.notifications.length + ")" : "")
                visible: !!cloud.capabilities.activity
                onClicked: pageStack.push(Qt.resolvedUrl("../pages/ActivityPage.qml"))
            }
            MenuEntry {
                icon: "image://theme/icon-m-transfer"
                text: qsTrId("cloudy-menu-transfers") + (transfers.openCount + transfers.problemCount
                                                         ? " (" + (transfers.openCount + transfers.problemCount) + ")" : "")
                onClicked: pageStack.push(Qt.resolvedUrl("../pages/TransfersPage.qml"))
            }
            MenuEntry {
                icon: "image://theme/icon-m-device-download"
                text: qsTrId("cloudy-menu-local")
                onClicked: pageStack.push(Qt.resolvedUrl("../pages/LocalPage.qml"))
            }
            MenuEntry {
                readonly property int questions: folderSync.folders.reduce(function(n, f) { return n + f.gone }, 0)
                icon: "image://theme/icon-m-sync"
                text: qsTrId("cloudy-sync-title") + (questions ? " (" + questions + ")" : "")
                onClicked: pageStack.push(Qt.resolvedUrl("../pages/SyncPage.qml"))
            }
            MenuEntry {
                icon: "image://theme/icon-m-play"
                //% "Now playing: %1"
                text: qsTrId("cloudy-music-now").arg(app.music.title)
                visible: app.music.track !== null
                onClicked: pageStack.push(Qt.resolvedUrl("../pages/MusicPage.qml"))
            }
            MenuEntry {
                icon: "image://theme/icon-m-music"
                //% "Music"
                text: qsTrId("cloudy-menu-music")
                onClicked: page.show("audio", text)
            }
            MenuEntry {
                icon: "image://theme/icon-m-search"
                //% "Search"
                text: qsTrId("cloudy-menu-search")
                onClicked: pageStack.push(Qt.resolvedUrl("../pages/SearchPage.qml"))
            }
            MenuEntry {
                icon: "image://theme/icon-m-delete"
                //% "Deleted files"
                text: qsTrId("cloudy-menu-trash")
                visible: !!cloud.capabilities.files && !!cloud.capabilities.files.undelete
                onClicked: pageStack.push(Qt.resolvedUrl("../pages/TrashPage.qml"))
            }
            MenuEntry {
                icon: "image://theme/icon-m-setting"
                //% "Settings"
                text: qsTrId("cloudy-menu-settings")
                onClicked: pageStack.push(Qt.resolvedUrl("../pages/SettingsPage.qml"))
            }
        }
        VerticalScrollDecorator {}
    }
}
