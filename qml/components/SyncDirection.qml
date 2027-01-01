// SPDX-License-Identifier: GPL-3.0-only
// From the server only, or both ways; with what that means.
import QtQuick 2.6
import Sailfish.Silica 1.0

Column {
    id: column

    property bool both
    signal chosen(bool both)

    width: parent.width
    ComboBox {
        //% "Direction"
        label: qsTrId("cloudy-sync-direction")
        currentIndex: column.both ? 1 : 0
        menu: ContextMenu {
            MenuItem {
                //% "Server to phone"
                text: qsTrId("cloudy-sync-down")
                onClicked: column.chosen(false)
            }
            MenuItem {
                //% "Both ways"
                text: qsTrId("cloudy-sync-both")
                onClicked: column.chosen(true)
            }
        }
    }
    Label {
        x: Theme.horizontalPageMargin
        width: parent.width - 2 * x
        wrapMode: Text.Wrap
        font.pixelSize: Theme.fontSizeSmall
        color: Theme.secondaryHighlightColor
        text: (column.both
               //% "New and changed files go in both directions. If a file was changed on both sides, both versions stay."
               ? qsTrId("cloudy-sync-both-hint")
               //% "New and changed files come to the phone. Nothing on the server is changed. Files you delete on the phone stay deleted there until they change on the server."
               : qsTrId("cloudy-sync-down-hint"))
              //% "Before Cloudy deletes anything, it asks. Hidden files and empty folders are left out. This works while Cloudy is open."
              + "\n\n" + qsTrId("cloudy-sync-hint")
    }
}
