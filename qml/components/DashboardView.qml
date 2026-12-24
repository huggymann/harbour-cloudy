// SPDX-License-Identifier: GPL-3.0-only
// The start: greeting, storage, the newest photos, and every widget of the server's dashboard that
// offers its content to apps (the Android app shows those one by one on the home screen).
import QtQuick 2.6
import QtGraphicalEffects 1.0
import Sailfish.Silica 1.0
import harbour.cloudy 1.0

Item {
    id: page

    property Page host // the main page
    property bool heading
    readonly property bool selecting: false
    readonly property string subtitle: ""
    property var widgets: []
    property var content: ({}) // widget id → { items, emptyContentMessage }
    property bool busy: true
    property string error
    property int waiting
    property double loadedAt
    readonly property int columns: Math.max(4, Math.floor(width / Theme.itemSizeHuge))
    // Widgets that have a page in Cloudy.
    readonly property var places: ({
        "activity": function() { pageStack.push(Qt.resolvedUrl("../pages/ActivityPage.qml")) },
        "files-favorites": function() {
            pageStack.push(Qt.resolvedUrl("../pages/FilesPage.qml"), { view: "favorites", title: qsTrId("cloudy-menu-favorites") })
        },
        "recommendations": function() {
            pageStack.push(Qt.resolvedUrl("../pages/FilesPage.qml"), { view: "recent", title: qsTrId("cloudy-menu-recent") })
        }
    })

    function isWeb(link) { return /^https?:\/\//.test(link || "") }
    // Pictures only from the account's own server.
    function ownPicture(url) {
        return url && url.indexOf(cloud.server + "/") === 0 ? url : ""
    }
    function fileId(link) {
        var file = (link || "").indexOf(cloud.server + "/") === 0 && /\/f\/(\d+)$/.exec(link)
        return file ? file[1] : ""
    }
    function open(link) {
        if (fileId(link)) app.openId(page, fileId(link))
        else if (isWeb(link)) Qt.openUrlExternally(link)
    }
    function greeting() {
        var hour = new Date().getHours()
        //% "Good morning"
        return hour >= 4 && hour < 11 ? qsTrId("cloudy-dashboard-morning")
               //% "Good evening"
               : hour >= 18 || hour < 4 ? qsTrId("cloudy-dashboard-evening")
               //% "Hello"
               : qsTrId("cloudy-dashboard-day")
    }
    function load() {
        busy = true
        loadedAt = Date.now()
        photos.refresh()
        cloud.ocs(page, "GET", "apps/dashboard/api/v1/widgets", {}, function(error, data) {
            page.error = error
            if (error || !data) { busy = false; return }
            // The user's own order first; older servers don't tell it.
            cloud.ocs(page, "GET", "apps/dashboard/api/v3/layout", {}, function(error, answer) {
                var layout = !error && answer && answer.layout ? answer.layout : []
                var list = []
                for (var id in data)
                    if ((data[id].item_api_versions || []).length > 0) list.push(data[id])
                function place(w) { var at = layout.indexOf(w.id); return at < 0 ? 1000 + w.order : at }
                list.sort(function(a, b) { return place(a) - place(b) || (a.title < b.title ? -1 : 1) })
                loadItems(list)
            })
        })
    }
    function loadItems(list) {
        var versions = { 1: {}, 2: {} }
        var counts = { 1: 0, 2: 0 }
        list.forEach(function(w) {
            var v = w.item_api_versions.indexOf(2) >= 0 ? 2 : 1
            versions[v]["widgets[" + counts[v]++ + "]"] = w.id
        })
        var found = {}
        waiting = (counts[1] ? 1 : 0) + (counts[2] ? 1 : 0)
        if (waiting === 0) { widgets = list; busy = false }
        for (var v = 1; v <= 2; ++v) if (counts[v]) (function(v) {
            versions[v].limit = 8
            cloud.ocs(page, "GET", "apps/dashboard/api/v" + v + "/widget-items", versions[v], function(error, data) {
                if (error) page.error = error
                for (var id in data)
                    found[id] = v === 2 ? data[id] : { items: data[id] }
                if (--waiting > 0) return
                // What has something to show comes first.
                function empty(w) { return found[w.id] && (found[w.id].items || []).length > 0 ? 0 : 1 }
                content = found
                widgets = list.filter(function(w) { return !empty(w) }).concat(list.filter(empty))
                busy = false
            })
        })(v)
    }
    Component.onCompleted: load()
    Connections {
        target: Qt.application
        onActiveChanged: if (Qt.application.active && Date.now() - page.loadedAt > 5 * 60 * 1000) page.load()
    }

    FileModel { id: photos; view: "media"; limit: 8 }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            busy: page.busy
            MenuItem { text: qsTrId("cloudy-refresh"); onClicked: page.load() }
        }
        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingMedium

            BackgroundItem {
                width: parent.width
                height: Theme.itemSizeExtraLarge
                onClicked: pageStack.push(Qt.resolvedUrl("../pages/AccountsPage.qml"))
                Avatar {
                    id: avatar
                    x: Theme.horizontalPageMargin
                    anchors.verticalCenter: parent.verticalCenter
                    width: Theme.itemSizeMedium
                    user: cloud.user
                    name: cloud.displayName
                }
                Column {
                    anchors {
                        left: avatar.right
                        leftMargin: Theme.paddingLarge
                        right: parent.right
                        rightMargin: Theme.horizontalPageMargin
                        verticalCenter: parent.verticalCenter
                    }
                    spacing: Theme.paddingSmall
                    Label {
                        width: parent.width
                        textFormat: Text.PlainText
                        text: page.greeting() + ", " + cloud.displayName
                        font.pixelSize: Theme.fontSizeLarge
                        truncationMode: TruncationMode.Fade
                    }
                    Rectangle {
                        visible: cloud.quotaTotal > 0
                        width: parent.width
                        height: Theme.paddingSmall
                        radius: height / 2
                        color: Theme.rgba(Theme.primaryColor, 0.15)
                        Rectangle {
                            width: Math.max(height, parent.width * Math.min(1, cloud.quotaUsed / Math.max(1, cloud.quotaTotal)))
                            height: parent.height
                            radius: height / 2
                            color: app.accent
                        }
                    }
                    Label {
                        visible: cloud.quotaUsed > 0
                        text: cloud.quotaTotal > 0
                              ? qsTrId("cloudy-menu-quota").arg(Format.formatFileSize(cloud.quotaUsed))
                                                           .arg(Format.formatFileSize(cloud.quotaTotal))
                              //% "%1 used"
                              : qsTrId("cloudy-dashboard-used").arg(Format.formatFileSize(cloud.quotaUsed))
                        font.pixelSize: Theme.fontSizeExtraSmall
                        color: Theme.secondaryColor
                    }
                }
            }

            Card {
                id: photoCard
                visible: photos.count > 0
                //% "Latest photos"
                title: qsTrId("cloudy-dashboard-photos")
                icon: "image://theme/icon-m-image"
                onClicked: page.host.show("Gallery")
                Grid {
                    columns: page.columns
                    spacing: Theme.paddingSmall
                    Repeater {
                        // Whole rows only, if there is more than one.
                        model: photos.count > page.columns ? Math.floor(Math.min(8, photos.count) / page.columns) * page.columns : photos.count
                        BackgroundItem {
                            id: photo
                            readonly property var entry: photos.count > 0 ? photos.get(index) : null
                            width: (photoCard.innerWidth - (page.columns - 1) * Theme.paddingSmall) / page.columns
                            height: width
                            onClicked: {
                                var all = []
                                for (var i = 0; i < photos.count; ++i) all.push(photos.get(i))
                                app.view(entry, all)
                            }
                            FileIcon { anchors.fill: parent; entry: photo.entry }
                        }
                    }
                }
            }

            Repeater {
                model: page.widgets
                Card {
                    id: card
                    readonly property var info: modelData
                    readonly property var mine: page.content[info.id] || {}
                    readonly property var items: mine.items || []
                    readonly property bool files: items.length > 0
                                                  && items.every(function(i) { return page.fileId(i.link) !== "" })

                    title: info.title
                    icon: page.ownPicture(info.icon_url)
                    more: !!page.places[info.id] || page.isWeb(info.widget_url)
                    onClicked: page.places[info.id] ? page.places[info.id]() : Qt.openUrlExternally(info.widget_url)

                    Label {
                        width: parent.width
                        visible: card.items.length === 0
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        color: Theme.secondaryColor
                        font.pixelSize: Theme.fontSizeSmall
                        text: card.mine.emptyContentMessage || qsTrId("cloudy-files-empty")
                    }
                    Grid { // files as tiles
                        visible: card.files
                        columns: page.columns
                        columnSpacing: Theme.paddingSmall
                        rowSpacing: Theme.paddingSmall
                        Repeater {
                            model: card.files ? card.items : []
                            BackgroundItem {
                                id: tile
                                width: (card.innerWidth - (page.columns - 1) * Theme.paddingSmall) / page.columns
                                height: width + tileName.height
                                onClicked: page.open(modelData.link)
                                Rectangle {
                                    width: parent.width
                                    height: width
                                    color: Theme.rgba(Theme.primaryColor, 0.08)
                                    WidgetPicture {
                                        anchors.fill: parent
                                        source: page.ownPicture(modelData.iconUrl || modelData.overlayIconUrl)
                                    }
                                }
                                Label {
                                    id: tileName
                                    y: parent.width
                                    width: parent.width
                                    textFormat: Text.PlainText
                                    text: modelData.title
                                    font.pixelSize: Theme.fontSizeTiny
                                    truncationMode: TruncationMode.Fade
                                    highlighted: tile.highlighted
                                }
                            }
                        }
                    }
                    Repeater { // anything else as rows
                        model: card.files ? [] : card.items.slice(0, 4)
                        BackgroundItem {
                            id: row
                            width: card.innerWidth
                            height: Math.max(Theme.itemSizeSmall, texts.height + Theme.paddingMedium)
                            enabled: page.isWeb(modelData.link)
                            onClicked: page.open(modelData.link)
                            WidgetPicture {
                                id: picture
                                anchors.verticalCenter: parent.verticalCenter
                                width: Theme.iconSizeMedium
                                height: width
                                source: page.ownPicture(modelData.iconUrl || modelData.overlayIconUrl)
                            }
                            Column {
                                id: texts
                                anchors {
                                    left: picture.right
                                    leftMargin: Theme.paddingMedium
                                    right: parent.right
                                    verticalCenter: parent.verticalCenter
                                }
                                Label {
                                    width: parent.width
                                    textFormat: Text.PlainText
                                    text: modelData.title
                                    font.pixelSize: Theme.fontSizeSmall
                                    wrapMode: Text.Wrap
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                    highlighted: row.highlighted
                                }
                                Label {
                                    width: parent.width
                                    visible: text !== ""
                                    textFormat: Text.PlainText
                                    text: modelData.subtitle
                                    font.pixelSize: Theme.fontSizeExtraSmall
                                    color: Theme.secondaryColor
                                    truncationMode: TruncationMode.Fade
                                }
                            }
                        }
                    }
                }
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: page.error !== "" && !page.busy
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: page.error
                color: Theme.secondaryHighlightColor
            }
            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                size: BusyIndicatorSize.Medium
                running: page.busy && page.widgets.length === 0
                visible: running
            }
        }
        VerticalScrollDecorator {}
    }
}
