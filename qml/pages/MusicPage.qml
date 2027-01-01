// SPDX-License-Identifier: GPL-3.0-only
// What the music player (MusicPlayer.qml) plays, with its controls.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    readonly property var music: app.music

    allowedOrientations: Orientation.All

    SilicaListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: controls.top }
        clip: true
        model: page.music.tracks.length
        currentIndex: page.music.index
        highlightFollowsCurrentItem: false
        header: PageHeader {
            title: qsTrId("cloudy-menu-music")
            //% "%1 of %2"
            description: page.music.track ? qsTrId("cloudy-music-count").arg(page.music.index + 1).arg(page.music.tracks.length) : ""
        }
        delegate: ListItem {
            id: item
            readonly property var track: page.music.tracks[index] || ({ name: "", path: "" })
            readonly property bool current: index === page.music.index
            contentHeight: Theme.itemSizeSmall
            onClicked: current ? page.music.toggle() : page.music.play(page.music.tracks, index)
            Icon {
                id: icon
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                source: "image://theme/icon-m-" + (item.current && page.music.playing ? "pause" : "play")
                opacity: item.current ? 1 : 0
                highlighted: true
            }
            Label {
                anchors {
                    left: icon.right
                    leftMargin: Theme.paddingMedium
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                textFormat: Text.PlainText
                text: item.track.name
                truncationMode: TruncationMode.Fade
                highlighted: item.highlighted || item.current
            }
        }
        VerticalScrollDecorator {}
    }

    Column {
        id: controls
        anchors { bottom: parent.bottom; bottomMargin: Theme.paddingMedium }
        width: parent.width
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            horizontalAlignment: Text.AlignHCenter
            textFormat: Text.PlainText
            text: page.music.title
            color: Theme.highlightColor
            truncationMode: TruncationMode.Fade
        }
        Label {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            horizontalAlignment: Text.AlignHCenter
            textFormat: Text.PlainText
            text: page.music.error !== "" ? page.music.error : page.music.artist
            font.pixelSize: Theme.fontSizeExtraSmall
            color: page.music.error !== "" ? Theme.errorColor : Theme.secondaryHighlightColor
            truncationMode: TruncationMode.Fade
        }
        Binding { target: slider; property: "value"; value: page.music.position; when: !slider.down }
        Slider {
            id: slider
            width: parent.width
            minimumValue: 0
            maximumValue: Math.max(1, page.music.duration)
            enabled: page.music.seekable
            handleVisible: enabled
            valueText: app.clock(value)
            label: app.clock(page.music.duration)
            onReleased: page.music.seek(value)
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Theme.paddingLarge * 2
            IconButton {
                icon.source: "image://theme/icon-m-previous"
                anchors.verticalCenter: parent.verticalCenter
                enabled: page.music.track !== null
                onClicked: page.music.previous()
            }
            Item {
                width: Theme.itemSizeLarge
                height: width
                IconButton {
                    anchors.centerIn: parent
                    visible: !busy.running
                    icon.source: "image://theme/icon-l-" + (page.music.playing ? "pause" : "play")
                    enabled: page.music.track !== null
                    onClicked: page.music.toggle()
                }
                BusyIndicator { id: busy; anchors.centerIn: parent; size: BusyIndicatorSize.Medium; running: page.music.busy }
            }
            IconButton {
                icon.source: "image://theme/icon-m-next"
                anchors.verticalCenter: parent.verticalCenter
                enabled: page.music.index + 1 < page.music.tracks.length
                onClicked: page.music.next()
            }
        }
    }
}
