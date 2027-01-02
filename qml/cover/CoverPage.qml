// SPDX-License-Identifier: GPL-3.0-only
// The music that is playing, or what is being transferred or waits for it; otherwise the account.
import QtQuick 2.6
import Sailfish.Silica 1.0

CoverBackground {
    id: cover
    readonly property bool music: app.music.track !== null
    readonly property int pending: transfers.openCount + autoUpload.waiting

    CoverPlaceholder {
        visible: cover.pending === 0 && !cover.music
        text: cloud.ready ? cloud.displayName : "Cloudy"
        icon.source: "/usr/share/icons/hicolor/172x172/apps/harbour-cloudy.png"
    }
    Column {
        visible: cover.music
        anchors { centerIn: parent; verticalCenterOffset: -Theme.paddingLarge }
        width: parent.width - 2 * Theme.paddingMedium
        spacing: Theme.paddingMedium
        Icon { anchors.horizontalCenter: parent.horizontalCenter; source: "image://theme/icon-m-music" }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            maximumLineCount: 3
            elide: Text.ElideRight
            textFormat: Text.PlainText
            text: app.music.title
        }
    }
    Column {
        visible: cover.pending > 0 && !cover.music
        anchors { centerIn: parent; verticalCenterOffset: -Theme.paddingLarge } // room for the action
        width: parent.width - 2 * Theme.paddingMedium
        spacing: Theme.paddingLarge
        Icon {
            visible: !transfers.active
            anchors.horizontalCenter: parent.horizontalCenter
            source: "image://theme/icon-m-" + (transfers.paused ? "wlan-no-signal" : "history")
        }
        ProgressCircle {
            visible: transfers.active
            anchors.horizontalCenter: parent.horizontalCenter
            width: Theme.itemSizeLarge
            height: width
            value: transfers.progress
            progressColor: app.accent
        }
        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: transfers.active
                  //% "%n transfer(s) left"
                  ? qsTrId("cloudy-cover-left", cover.pending)
                  //% "%n file(s) waiting"
                  : qsTrId("cloudy-cover-waiting", cover.pending)
        }
        Label {
            visible: !transfers.active && text !== ""
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            font.pixelSize: Theme.fontSizeExtraSmall
            color: Theme.secondaryColor
            text: transfers.paused
                  //% "for Wi-Fi"
                  ? qsTrId("cloudy-cover-wifi")
                  : transfers.unreachable
                    //% "for the server"
                    ? qsTrId("cloudy-cover-server") : ""
        }
    }
    CoverActionList {
        enabled: cover.music
        CoverAction {
            iconSource: "image://theme/icon-cover-" + (app.music.playing ? "pause" : "play")
            onTriggered: app.music.toggle()
        }
        CoverAction { iconSource: "image://theme/icon-cover-next-song"; onTriggered: app.music.next() }
    }
    CoverActionList {
        enabled: accounts.state === "ready" && !cover.music
        CoverAction { iconSource: "image://theme/icon-cover-search"; onTriggered: app.search() }
    }
}
