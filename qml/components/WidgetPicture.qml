// SPDX-License-Identifier: GPL-3.0-only
// The picture of a dashboard item: a preview or avatar fills the space; a sign (SVG, drawn in black
// by the server) is smaller and takes the text colour.
import QtQuick 2.6
import QtGraphicalEffects 1.0
import Sailfish.Silica 1.0

Item {
    id: picture

    property string source
    readonly property bool sign: /\.svg(\?|$)/.test(source)

    Image {
        id: image
        anchors.centerIn: parent
        width: picture.sign ? Math.min(Theme.iconSizeMedium, parent.width * 0.6) : parent.width
        height: width
        visible: !picture.sign
        asynchronous: true
        fillMode: Image.PreserveAspectCrop
        clip: true
        sourceSize { width: width; height: height }
        source: picture.source
    }
    ColorOverlay { anchors.fill: image; visible: picture.sign; source: image; color: Theme.primaryColor }
}
