// SPDX-License-Identifier: GPL-3.0-only
// What is being transferred; otherwise the account.
import QtQuick 2.6
import Sailfish.Silica 1.0

CoverBackground {
    CoverPlaceholder {
        visible: !transfers.active
        text: cloud.ready ? cloud.displayName : "Cloudy"
        icon.source: "/usr/share/icons/hicolor/172x172/apps/harbour-cloudy.png"
    }
    Column {
        visible: transfers.active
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
        enabled: accounts.state === "ready"
        CoverAction { iconSource: "image://theme/icon-cover-search"; onTriggered: app.search() }
    }
}
