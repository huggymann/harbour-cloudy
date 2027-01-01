// SPDX-License-Identifier: GPL-3.0-only
// A share link as a QR code, for somebody next to you.
import QtQuick 2.6
import Sailfish.Silica 1.0
import harbour.cloudy 1.0

Page {
    id: page

    property string name
    property string link

    allowedOrientations: Orientation.All

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge
        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge
            PageHeader {
                //% "QR code"
                title: qsTrId("cloudy-share-qr")
                description: page.name
            }
            QrCode {
                anchors.horizontalCenter: parent.horizontalCenter
                width: Math.min(page.width, page.height) - 2 * Theme.horizontalPageMargin
                       - (page.isLandscape ? Theme.itemSizeLarge : 0)
                height: width
                text: page.link
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WrapAnywhere
                textFormat: Text.PlainText
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.highlightColor
                text: page.link
            }
        }
        VerticalScrollDecorator {}
    }
}
