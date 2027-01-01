// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0

ListItem {
    id: item

    property alias icon: image.source
    property alias text: label.text

    contentHeight: Theme.itemSizeSmall
    Icon {
        id: image
        x: Theme.horizontalPageMargin
        anchors.verticalCenter: parent.verticalCenter
        highlighted: item.highlighted
    }
    Label {
        textFormat: Text.PlainText
        id: label
        anchors {
            left: image.right
            leftMargin: Theme.paddingLarge
            right: parent.right
            rightMargin: Theme.horizontalPageMargin
            verticalCenter: parent.verticalCenter
        }
        truncationMode: TruncationMode.Fade
        highlighted: item.highlighted
    }
}
