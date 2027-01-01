// SPDX-License-Identifier: GPL-3.0-only
// A user's round picture from the server, with the initial until it is there.
import QtQuick 2.6
import QtGraphicalEffects 1.0
import Sailfish.Silica 1.0

Item {
    id: avatar

    property string user
    property string name
    property url source: user !== "" && cloud.ready ? cloud.avatarUrl(user, 128) : ""

    width: Theme.iconSizeMedium
    height: width

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: cloud.color
        visible: picture.status !== Image.Ready

        Label {
            anchors.centerIn: parent
            textFormat: Text.PlainText
            text: (avatar.name || avatar.user).charAt(0).toUpperCase()
            color: "white"
            font.pixelSize: parent.height / 2
        }
    }
    Image {
        id: picture
        anchors.fill: parent
        source: avatar.source
        sourceSize { width: 128; height: 128 }
        visible: false
    }
    Rectangle {
        id: circle
        anchors.fill: parent
        radius: width / 2
        visible: false
    }
    OpacityMask {
        anchors.fill: parent
        source: picture
        maskSource: circle
        visible: picture.status === Image.Ready
    }
}
