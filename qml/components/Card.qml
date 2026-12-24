// SPDX-License-Identifier: GPL-3.0-only
// A box on the dashboard: a round sign in the server's colour, a title, and the content below.
import QtQuick 2.6
import QtGraphicalEffects 1.0
import Sailfish.Silica 1.0

Rectangle {
    id: card

    property string title
    property alias icon: sign.source
    property bool more: true // something opens when the title is tapped
    default property alias content: body.data
    readonly property real innerWidth: body.width
    signal clicked

    x: Theme.paddingMedium
    width: parent.width - 2 * x
    height: body.y + body.height + Theme.paddingMedium
    radius: Theme.paddingMedium
    color: Theme.rgba(Theme.primaryColor, 0.08)

    BackgroundItem {
        id: head
        width: parent.width
        height: Theme.itemSizeSmall
        enabled: card.more
        onClicked: card.clicked()

        Rectangle {
            id: circle
            x: Theme.paddingMedium
            anchors.verticalCenter: parent.verticalCenter
            width: Theme.iconSizeMedium * 0.8
            height: width
            radius: width / 2
            color: cloud.color
            Image {
                id: sign
                anchors.centerIn: parent
                width: Math.round(parent.width * 0.58)
                height: width
                visible: false
                sourceSize { width: width; height: height }
            }
            ColorOverlay { anchors.fill: sign; source: sign; color: "white" }
        }
        Label {
            anchors {
                left: circle.right
                leftMargin: Theme.paddingMedium
                right: arrow.left
                rightMargin: Theme.paddingSmall
                verticalCenter: parent.verticalCenter
            }
            textFormat: Text.PlainText
            text: card.title
            color: Theme.highlightColor
            truncationMode: TruncationMode.Fade
        }
        Icon {
            id: arrow
            anchors { right: parent.right; rightMargin: Theme.paddingSmall; verticalCenter: parent.verticalCenter }
            visible: card.more
            source: "image://theme/icon-m-right"
            opacity: 0.6
            highlighted: head.highlighted
        }
    }
    Column {
        id: body
        x: Theme.paddingMedium
        y: head.height
        width: parent.width - 2 * x
    }
}
