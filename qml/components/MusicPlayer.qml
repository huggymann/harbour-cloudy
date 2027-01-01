// SPDX-License-Identifier: GPL-3.0-only
// Plays a list of music files, also while other pages are open or Cloudy is in the background; the
// lock screen and headsets control it through Sailfish's MPRIS module. Each file is the copy on the
// phone or a stream through a temporary link, as in MediaPage.
import QtQuick 2.6
import QtMultimedia 5.6
import Amber.Mpris 1.0
import Nemo.KeepAlive 1.2

Item {
    id: music

    property var tracks: [] // file entries
    property int index: -1
    readonly property var track: index >= 0 && index < tracks.length ? tracks[index] : null
    readonly property bool playing: player.playbackState === MediaPlayer.PlayingState
    readonly property bool busy: error === "" && track !== null
                                 && (waiting || player.status === MediaPlayer.Loading || player.status === MediaPlayer.Stalled)
    readonly property string title: player.metaData.title || (track ? track.name.replace(/\.[^.]+$/, "") : "")
    readonly property string artist: player.metaData.contributingArtist || player.metaData.albumArtist || ""
    readonly property alias position: player.position
    readonly property alias duration: player.duration
    readonly property alias seekable: player.seekable
    property string error
    property bool waiting      // for the link, or for the download
    property int request       // answers for an earlier track are ignored
    property string download   // the path to play when it is on the phone

    function play(list, start) {
        tracks = list
        index = start
        load()
    }
    function load() {
        player.stop()
        player.source = ""
        error = ""
        download = ""
        waiting = false
        var mine = ++request
        if (!track) return
        var local = transfers.localFile(track)
        if (local !== "") {
            begin(app.fileUrl(local))
            return
        }
        waiting = true
        if (cloud.ownCertificate) { // the media player would refuse the server
            download = track.path
            transfers.download(track)
            return
        }
        cloud.ocs(music, "POST", "apps/dav/api/v1/direct", { fileId: track.fileId }, function(error, data) {
            if (mine !== music.request) return
            music.waiting = false
            music.error = error
            if (!error) begin(data.url)
        })
    }
    function begin(url) {
        waiting = false
        player.source = url
        player.play()
    }
    function toggle() {
        if (playing) player.pause()
        else if (error !== "") load()
        else player.play()
    }
    function pause() { player.pause() }
    function next() {
        if (index + 1 < tracks.length) { ++index; load() }
        else player.stop()
    }
    function previous() {
        if (player.position > 3000 || index === 0) player.seek(0)
        else if (index > 0) { --index; load() }
    }
    function seek(ms) { player.seek(Math.max(0, Math.min(ms, player.duration))) }
    function stop() {
        index = -1
        tracks = []
        load()
    }

    Connections { target: cloud; onAccountChanged: music.stop() }
    Connections {
        target: music.download !== "" ? transfers : null
        onDownloaded: if (remote === music.download) { music.download = ""; music.begin(app.fileUrl(local)) }
        onFailed: if (remote === music.download) { music.download = ""; music.waiting = false; music.error = error }
    }
    KeepAlive { enabled: music.playing || (music.waiting && !Qt.application.active) }
    MediaPlayer {
        id: player
        onStatusChanged: if (status === MediaPlayer.EndOfMedia) music.next()
        onError: if (source != "") music.error = qsTrId("cloudy-media-error")
    }
    MprisPlayer {
        id: mpris
        serviceName: "harbour-cloudy"
        identity: "Cloudy"
        desktopEntry: "harbour-cloudy"
        canControl: true // others read it only once
        canPlay: music.track !== null && !music.playing
        canPause: music.playing
        canSeek: music.track !== null && player.seekable
        canGoNext: music.index + 1 < music.tracks.length
        canGoPrevious: music.track !== null
        playbackStatus: music.playing ? Mpris.Playing : music.track ? Mpris.Paused : Mpris.Stopped
        metaData.title: music.title
        metaData.contributingArtist: music.artist
        metaData.duration: player.duration
        onPlayRequested: if (!music.playing) music.toggle()
        onPauseRequested: music.pause()
        onPlayPauseRequested: music.toggle()
        onStopRequested: music.pause()
        onNextRequested: music.next()
        onPreviousRequested: music.previous()
        onPositionRequested: position = player.position
        onSeekRequested: { music.seek(player.position + offset); seeked(Math.max(0, player.position + offset)) }
        onSetPositionRequested: { music.seek(position); seeked(position) }
        onRaiseRequested: app.activate()
        canRaise: true
    }
}
