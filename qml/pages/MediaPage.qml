// SPDX-License-Identifier: GPL-3.0-only
// Plays video and audio: the copy on the phone, or a stream through a temporary link from the
// server (as the Android app does), so that the password never reaches the media player.
import QtQuick 2.6
import QtMultimedia 5.6
import Sailfish.Silica 1.0
import Nemo.KeepAlive 1.2

Page {
    id: page

    property var entry
    property string error
    property bool controls: true
    readonly property bool video: /^video\//.test(entry.mime)
    readonly property bool playing: player.playbackState === MediaPlayer.PlayingState

    allowedOrientations: Orientation.All

    property bool downloading
    function clock(ms) {
        var s = Math.floor(ms / 1000)
        var m = Math.floor(s / 60)
        s %= 60
        return m + ":" + (s < 10 ? "0" : "") + s
    }

    Connections {
        target: page.downloading ? transfers : null
        onDownloaded: if (remote === page.entry.path) { page.downloading = false; player.source = app.fileUrl(local); player.play() }
        onFailed: if (remote === page.entry.path) { page.downloading = false; page.error = error }
    }
    Component.onCompleted: {
        var local = transfers.localFile(entry)
        if (local !== "") {
            player.source = app.fileUrl(local)
            player.play()
            return
        }
        if (cloud.ownCertificate) { // the media player would refuse the server
            downloading = true
            transfers.download(entry)
            return
        }
        cloud.ocs(page, "POST", "apps/dav/api/v1/direct", { fileId: entry.fileId }, function(error, data) {
            page.error = error
            if (!error) {
                player.source = data.url
                player.play()
            }
        })
    }
    Component.onDestruction: player.stop()
    onStatusChanged: if (status === PageStatus.Deactivating && video) player.pause()

    DisplayBlanking { preventBlanking: page.video && page.playing && Qt.application.active }
    MediaPlayer {
        id: player
        //% "This file can't be played"
        onError: page.error = qsTrId("cloudy-media-error")
    }
    Timer { running: page.playing && page.controls && page.video; interval: 3500; onTriggered: page.controls = false }

    Rectangle { anchors.fill: parent; color: "black"; visible: page.video }
    VideoOutput { anchors.fill: parent; source: player; visible: page.video }
    Icon {
        anchors.centerIn: parent
        visible: !page.video
        source: "image://theme/icon-l-music"
    }
    MouseArea { anchors.fill: parent; onClicked: page.controls = !page.controls }
    PageHeader { title: page.entry.name; visible: page.controls }
    BusyIndicator {
        anchors.centerIn: parent
        size: BusyIndicatorSize.Large
        running: page.error === "" && (player.source == "" || player.status === MediaPlayer.Loading
                                       || player.status === MediaPlayer.Stalled)
    }
    InfoLabel { anchors.verticalCenter: parent.verticalCenter; visible: text !== ""; text: page.error }

    Column {
        anchors { bottom: parent.bottom; bottomMargin: Theme.paddingLarge }
        width: parent.width
        visible: page.controls
        Binding { target: slider; property: "value"; value: player.position; when: !slider.down }
        Slider {
            width: parent.width
            minimumValue: 0
            maximumValue: Math.max(1, player.duration)
            enabled: player.seekable
            handleVisible: enabled
            valueText: page.clock(value)
            label: page.clock(player.duration)
            onReleased: player.seek(value)
            id: slider
        }
        IconButton {
            anchors.horizontalCenter: parent.horizontalCenter
            icon.source: "image://theme/" + (page.playing ? "icon-l-pause" : "icon-l-play")
            onClicked: page.playing ? player.pause() : player.play()
        }
    }
}
