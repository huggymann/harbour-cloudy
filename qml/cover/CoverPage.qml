// SPDX-License-Identifier: GPL-3.0-only
// The music that is playing, or what is being transferred; otherwise the account.
import QtQuick 2.6
import Sailfish.Silica 1.0

CoverBackground {
    id: cover
    readonly property bool music: app.music.track !== null

    CoverPlaceholder {
        visible: !transfers.active && !cover.music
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
        visible: transfers.active && !cover.music
        anchors { centerIn: parent; verticalCenterOffset: -Theme.paddingLarge } // room for the action
        width: parent.width - 2 * Theme.paddingMedium
        spacing: Theme.paddingLarge
        ProgressCircle {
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
            //% "%n transfer(s) left"
            text: qsTrId("cloudy-cover-left", transfers.openCount)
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
