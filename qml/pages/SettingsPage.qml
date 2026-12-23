// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0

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
            Label {
                x: Theme.horizontalPageMargin
                text: "Cloudy " + appVersion
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
            }
        }
    }
}
