// SPDX-License-Identifier: GPL-3.0-only
// The main screen: swipe between the dashboard, files, media, albums and everything else. The name
// of the shown one is in the middle at the top, its neighbours beside it.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    // Changes only when a tab comes or goes, so that the others keep their place. Until the server
    // has said which apps it has, all tabs are there.
    readonly property string shown: {
        var known = cloud.apps.length > 0
        return ["Dashboard", "Files", "Gallery", "Albums", "More"].filter(function(tab) {
            return !known || (tab === "Dashboard" ? cloud.apps.indexOf("dashboard") >= 0
                            : tab === "Albums" ? cloud.apps.indexOf("photos") >= 0 : true)
        }).join(" ")
    }
    readonly property var tabs: shown.split(" ")
    readonly property var view: pager.currentItem ? pager.currentItem.item : null
    property bool settled // the first tab is up: load its neighbours

    function title(tab) {
        //% "Dashboard"
        return tab === "Dashboard" ? qsTrId("cloudy-menu-dashboard")
               //% "Files"
               : tab === "Files" ? qsTrId("cloudy-files-title")
               //% "Media"
               : tab === "Gallery" ? qsTrId("cloudy-menu-media")
               //% "Albums"
               : tab === "Albums" ? qsTrId("cloudy-menu-albums")
               //% "More"
               : tab === "More" ? qsTrId("cloudy-menu-more") : ""
    }
    function show(tab) {
        var at = tabs.indexOf(tab)
        if (at >= 0) pager.currentIndex = at
    }

    allowedOrientations: Orientation.All

    Timer { running: true; interval: 1200; onTriggered: page.settled = true }

    Item {
        id: header
        width: parent.width
        height: page.isPortrait ? Theme.itemSizeLarge : Theme.itemSizeSmall
        z: 1

        // The names move with the finger, more slowly, so that both neighbours are in view.
        Repeater {
            model: page.tabs
            MouseArea {
                readonly property real distance: index - pager.contentX / Math.max(1, pager.width)
                x: (header.width - width) / 2 + distance * header.width * 0.36
                width: header.width * 0.4
                height: header.height
                visible: Math.abs(distance) < 1.6
                onClicked: pager.currentIndex = index
                Label {
                    anchors { centerIn: parent; verticalCenterOffset: -Theme.paddingSmall }
                    width: Math.min(implicitWidth, parent.width)
                    text: page.title(modelData)
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeLarge
                    color: Theme.highlightColor
                    opacity: Math.max(0.5, 1 - Math.abs(parent.distance) * 0.5)
                    scale: Math.max(0.65, 1 - Math.abs(parent.distance) * 0.35)
                }
            }
        }
        // Sailfish's glowing dots, which it draws only for its own pages: one on the border between
        // two screens, so that it sits half in view at the edge and moves along with the finger.
        Repeater {
            model: page.tabs.length - 1
            GlassItem {
                x: (index + 1) * header.width - pager.contentX * header.width / Math.max(1, pager.width) - width / 2
                anchors.verticalCenter: parent.verticalCenter
                visible: x > -width && x < header.width
                color: Theme.lightPrimaryColor
                backgroundColor: page.palette.backgroundGlowColor
                radius: 0.22
                falloffRadius: 0.18
            }
        }
        Row {
            anchors { bottom: parent.bottom; bottomMargin: Theme.paddingSmall; horizontalCenter: parent.horizontalCenter }
            spacing: Theme.paddingSmall
            Repeater {
                model: page.tabs.length
                Rectangle {
                    width: index === pager.currentIndex ? 3 * height : height
                    height: Math.round(Theme.paddingSmall * 0.8)
                    radius: height / 2
                    color: index === pager.currentIndex ? Theme.highlightColor : Theme.rgba(Theme.primaryColor, 0.3)
                    Behavior on width { NumberAnimation { duration: 150 } }
                }
            }
        }
    }
    Label {
        id: subtitle
        anchors { top: header.bottom; horizontalCenter: parent.horizontalCenter }
        width: Math.min(implicitWidth, parent.width - 2 * Theme.horizontalPageMargin)
        height: text === "" ? 0 : implicitHeight
        text: page.view ? page.view.subtitle : ""
        truncationMode: TruncationMode.Fade
        font.pixelSize: Theme.fontSizeExtraSmall
        color: Theme.secondaryHighlightColor
    }

    ListView {
        id: pager
        anchors { top: subtitle.bottom; left: parent.left; right: parent.right; bottom: parent.bottom }
        clip: true
        orientation: ListView.Horizontal
        snapMode: ListView.SnapOneItem
        highlightRangeMode: ListView.StrictlyEnforceRange
        highlightMoveDuration: 250
        boundsBehavior: Flickable.StopAtBounds
        cacheBuffer: width * 5 // every tab keeps its place
        interactive: !(page.view && page.view.selecting)
        onWidthChanged: positionViewAtIndex(currentIndex, ListView.Beginning)

        model: page.tabs
        delegate: Loader {
            id: tab
            property bool wanted
            readonly property bool near: Math.abs(index - pager.currentIndex) <= (page.settled ? 1 : 0)
            onNearChanged: if (near) wanted = true
            Component.onCompleted: {
                if (near) wanted = true
                setSource(Qt.resolvedUrl("../components/" + modelData + "View.qml"), { host: page, heading: false })
            }
            width: pager.width
            height: pager.height
            active: wanted
        }
    }
}
