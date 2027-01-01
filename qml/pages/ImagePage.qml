// SPDX-License-Identifier: GPL-3.0-only
// One image, or the images of a list, full screen: swipe between them, pinch or double tap to zoom. Shows the
// server's preview in screen size, so that large photos and HEIC open fast.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    property var images // a FileModel (see FileModel::images)
    property int current
    property bool album // the entries are places in an album, not files
    property var entry: images ? images.get(view.currentIndex) : {} // without `images`: the one to show
    property bool bars

    allowedOrientations: Orientation.All
    backNavigation: view.currentItem ? view.currentItem.scale1 && view.atXBeginning || bars : true

    Rectangle { anchors.fill: parent; color: "black" }

    SilicaListView {
        id: view
        anchors.fill: parent
        orientation: ListView.Horizontal
        snapMode: ListView.SnapOneItem
        highlightRangeMode: ListView.StrictlyEnforceRange
        highlightMoveDuration: 0
        cacheBuffer: width
        model: page.images ? page.images.count : 1
        Component.onCompleted: { currentIndex = page.current; positionViewAtIndex(page.current, ListView.Center) }

        delegate: Flickable {
            id: frame
            readonly property var entry: page.images ? page.images.get(index) : page.entry
            readonly property bool scale1: picture.zoom <= 1.01
            width: view.width
            height: view.height
            contentWidth: Math.max(width, picture.width)
            contentHeight: Math.max(height, picture.height)
            interactive: !scale1
            clip: true

            PinchArea {
                width: frame.contentWidth
                height: frame.contentHeight
                property real start
                onPinchStarted: start = picture.zoom
                onPinchUpdated: {
                    var before = picture.zoom
                    picture.zoom = Math.max(1, Math.min(5, start * pinch.scale))
                    var factor = picture.zoom / before
                    frame.contentX = Math.max(0, (frame.contentX + frame.width / 2) * factor - frame.width / 2)
                    frame.contentY = Math.max(0, (frame.contentY + frame.height / 2) * factor - frame.height / 2)
                }
                onPinchFinished: frame.returnToBounds()

                MouseArea {
                    anchors.fill: parent
                    onClicked: page.bars = !page.bars
                    onDoubleClicked: {
                        picture.zoom = frame.scale1 ? 2.5 : 1
                        frame.contentX = (frame.contentWidth - frame.width) / 2
                        frame.contentY = (frame.contentHeight - frame.height) / 2
                    }
                }
                Image {
                    id: picture
                    property real zoom: 1
                    readonly property real fit: implicitWidth > 0
                        ? Math.min(frame.width / implicitWidth, frame.height / implicitHeight) : 1
                    anchors.centerIn: parent
                    width: implicitWidth * fit * zoom
                    height: implicitHeight * fit * zoom
                    asynchronous: true
                    source: cloud.ready ? cloud.previewUrl(frame.entry.fileId, frame.entry.etag, 2048, false) : ""
                }
            }
            BusyIndicator {
                anchors.centerIn: parent
                size: BusyIndicatorSize.Large
                running: picture.status === Image.Loading
            }
            InfoLabel {
                anchors.verticalCenter: parent.verticalCenter
                visible: picture.status === Image.Error
                //% "This image can't be shown"
                text: qsTrId("cloudy-image-error")
            }
        }
    }
    Rectangle {
        width: parent.width
        height: header.height
        color: Theme.rgba("black", 0.6)
        visible: page.bars
        PageHeader { id: header; title: page.entry.name || "" }
    }
    Rectangle {
        anchors.bottom: parent.bottom
        width: parent.width
        height: Theme.itemSizeLarge
        color: Theme.rgba("black", 0.6)
        visible: page.bars
        IconButton {
            anchors.centerIn: parent
            icon.source: "image://theme/icon-m-about"
            onClicked: page.album ? app.openId(page, page.entry.fileId, true)
                                  : pageStack.push(Qt.resolvedUrl("DetailsPage.qml"), { entry: page.entry })
        }
    }
}
