// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0

Page {
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        Column {
            id: column
            width: parent.width
            PageHeader { title: qsTrId("cloudy-menu-settings") }
            ComboBox {
                readonly property var values: ["name", "date", "size"]
                //% "Sort by"
                label: qsTrId("cloudy-settings-sort")
                currentIndex: Math.max(0, values.indexOf(settings.sortBy))
                onCurrentIndexChanged: settings.sortBy = values[currentIndex]
                menu: ContextMenu {
                    MenuItem { text: qsTrId("cloudy-name") }
                    MenuItem { text: qsTrId("cloudy-details-modified") }
                    MenuItem { text: qsTrId("cloudy-details-size") }
                }
            }
            TextSwitch {
                //% "Reverse order"
                text: qsTrId("cloudy-settings-descending")
                checked: settings.sortDescending
                onCheckedChanged: settings.sortDescending = checked
            }
            TextSwitch {
                //% "Folders before files"
                text: qsTrId("cloudy-settings-folders")
                checked: settings.foldersFirst
                onCheckedChanged: settings.foldersFirst = checked
            }
            TextSwitch {
                //% "Favourites first"
                text: qsTrId("cloudy-settings-favorites")
                checked: settings.favoritesFirst
                onCheckedChanged: settings.favoritesFirst = checked
            }
            TextSwitch {
                //% "Show hidden files"
                text: qsTrId("cloudy-settings-hidden")
                checked: settings.showHidden
                onCheckedChanged: settings.showHidden = checked
            }
            TextSwitch {
                //% "Show files as a grid"
                text: qsTrId("cloudy-settings-grid")
                checked: settings.grid
                onCheckedChanged: settings.grid = checked
            }
            TextSwitch {
                //% "Transfer on Wi-Fi only"
                text: qsTrId("cloudy-settings-wifi")
                checked: settings.wifiOnly
                onCheckedChanged: settings.wifiOnly = checked
            }
            ValueButton {
                //% "Downloads"
                label: qsTrId("cloudy-settings-downloads")
                value: transfers.downloadFolder.replace(StandardPaths.home + "/", "")
                //% "In the folder Cloudy there. Files already on the phone stay where they are"
                description: qsTrId("cloudy-settings-downloads-hint")
                onClicked: pageStack.push(picker)
            }
            ValueButton {
                //% "Automatic upload"
                label: qsTrId("cloudy-auto-title")
                value: autoUpload.enabled
                       //% "On"
                       ? qsTrId("cloudy-on")
                       //% "Off"
                       : qsTrId("cloudy-off")
                //% "New photos, videos and other files"
                description: qsTrId("cloudy-auto-what")
                onClicked: pageStack.push(Qt.resolvedUrl("AutoUploadPage.qml"))
            }
            ValueButton {
                //% "Synchronised folders"
                label: qsTrId("cloudy-sync-title")
                value: folderSync.folders.length
                //% "Server folders that are also on the phone"
                description: qsTrId("cloudy-sync-what")
                onClicked: pageStack.push(Qt.resolvedUrl("SyncPage.qml"))
            }
            TextSwitch {
                //% "Lock with a PIN"
                text: qsTrId("cloudy-settings-lock")
                //% "Asked at the start and after a minute in the background"
                description: qsTrId("cloudy-settings-lock-hint")
                automaticCheck: false
                checked: settings.locked
                onClicked: settings.locked ? settings.setPin("")
                                           : pageStack.push(Qt.resolvedUrl("LockPage.qml"), { choose: true })
            }
            ComboBox {
                readonly property var values: ["", "de", "en"]
                //% "Language"
                label: qsTrId("cloudy-settings-language")
                //% "Applies when Cloudy is started again"
                description: qsTrId("cloudy-settings-language-hint")
                currentIndex: Math.max(0, values.indexOf(settings.language))
                onCurrentIndexChanged: settings.language = values[currentIndex]
                menu: ContextMenu {
                    MenuItem {
                        //% "Same as the phone"
                        text: qsTrId("cloudy-settings-language-system")
                    }
                    MenuItem { text: "Deutsch" }
                    MenuItem { text: "English" }
                }
            }
            ValueButton {
                //% "Error log"
                label: qsTrId("cloudy-log-title")
                value: errorLog.entries.length || qsTrId("cloudy-auto-dates-none")
                //% "For a bug report. Without names of files, servers or people"
                description: qsTrId("cloudy-log-what")
                onClicked: pageStack.push(Qt.resolvedUrl("LogPage.qml"))
            }
            Label {
                x: Theme.horizontalPageMargin
                text: "Cloudy " + appVersion
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
            }
        }
        VerticalScrollDecorator {}
    }

    Component {
        id: picker
        FolderPickerPage {
            dialogTitle: qsTrId("cloudy-pick")
            showSystemFiles: false
            onSelectedPathChanged: {
                if (selectedPath === "") return
                var error = transfers.setDownloadFolder(selectedPath)
                if (error !== "") app.report(error)
            }
        }
    }
}
