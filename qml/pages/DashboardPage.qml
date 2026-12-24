// SPDX-License-Identifier: GPL-3.0-only
// The server's dashboard: every widget that offers its content to apps. The Android app shows the
// same widgets one by one on the home screen.
import QtQuick 2.6
import QtGraphicalEffects 1.0
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    property var widgets: []
    property var content: ({}) // widget id → { items, emptyContentMessage }
    property bool busy: true
    property string error
    property int waiting

    // Pictures only from the account's own server.
    function ownPicture(url) {
        return url && url.indexOf(cloud.server + "/") === 0 ? url : ""
    }
    function open(link) {
        var file = link.indexOf(cloud.server + "/") === 0 && /\/f\/(\d+)$/.exec(link)
        if (file) app.openId(page, file[1])
        else if (/^https?:\/\//.test(link)) Qt.openUrlExternally(link)
    }
    function load() {
        busy = true
        cloud.ocs(page, "GET", "apps/dashboard/api/v1/widgets", {}, function(error, data) {
            page.error = error
            if (error || !data) { busy = false; return }
            // The user's own order first; servers before Nextcloud 29 don't tell it.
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
            versions[v].limit = 7
            cloud.ocs(page, "GET", "apps/dashboard/api/v" + v + "/widget-items", versions[v], function(error, data) {
                if (error) page.error = error
                for (var id in data)
                    found[id] = v === 2 ? data[id] : { items: data[id] }
                if (--waiting > 0) return
                content = found
                widgets = list
                busy = false
            })
        })(v)
    }
    Component.onCompleted: load()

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
            PageHeader { title: qsTrId("cloudy-menu-dashboard") }

            Repeater {
                model: page.widgets
                Column {
                    id: widget
                    readonly property var info: modelData
                    readonly property var mine: page.content[info.id] || {}
                    readonly property var items: mine.items || []
                    width: column.width

                    BackgroundItem {
                        height: Theme.itemSizeExtraSmall
                        enabled: /^https?:\/\//.test(widget.info.widget_url || "")
                        onClicked: Qt.openUrlExternally(widget.info.widget_url)
                        Item {
                            id: sign
                            x: Theme.horizontalPageMargin
                            anchors.verticalCenter: parent.verticalCenter
                            width: Theme.iconSizeSmall
                            height: width
                            Image {
                                id: signImage
                                anchors.fill: parent
                                visible: false
                                sourceSize { width: width; height: height }
                                source: page.ownPicture(widget.info.icon_url)
                            }
                            ColorOverlay { anchors.fill: parent; source: signImage; color: app.accent }
                        }
                        Label {
                            anchors {
                                left: sign.right
                                leftMargin: Theme.paddingMedium
                                right: parent.right
                                rightMargin: Theme.horizontalPageMargin
                                verticalCenter: parent.verticalCenter
                            }
                            textFormat: Text.PlainText
                            text: widget.info.title
                            color: Theme.highlightColor
                            truncationMode: TruncationMode.Fade
                        }
                    }
                    Label {
                        x: Theme.horizontalPageMargin
                        width: parent.width - 2 * x
                        height: implicitHeight + Theme.paddingLarge
                        visible: widget.items.length === 0
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                        color: Theme.secondaryColor
                        font.pixelSize: Theme.fontSizeSmall
                        text: widget.mine.emptyContentMessage || qsTrId("cloudy-files-empty")
                    }
                    Repeater {
                        model: widget.items
                        BackgroundItem {
                            id: item
                            height: Theme.itemSizeSmall
                            enabled: modelData.link !== ""
                            onClicked: page.open(modelData.link)
                            Item {
                                id: picture
                                readonly property string url: page.ownPicture(modelData.iconUrl || modelData.overlayIconUrl)
                                readonly property bool sign: /\.svg(\?|$)/.test(url) // drawn in black
                                x: Theme.horizontalPageMargin
                                anchors.verticalCenter: parent.verticalCenter
                                width: Theme.iconSizeMedium
                                height: width
                                Image {
                                    id: image
                                    anchors.centerIn: parent
                                    width: picture.sign ? Theme.iconSizeSmall : parent.width
                                    height: width
                                    visible: !picture.sign
                                    asynchronous: true
                                    fillMode: Image.PreserveAspectCrop
                                    clip: true
                                    sourceSize { width: width; height: height }
                                    source: picture.url
                                }
                                ColorOverlay {
                                    anchors.fill: image
                                    visible: picture.sign
                                    source: image
                                    color: Theme.primaryColor
                                }
                            }
                            Column {
                                anchors {
                                    left: picture.right
                                    leftMargin: Theme.paddingMedium
                                    right: parent.right
                                    rightMargin: Theme.horizontalPageMargin
                                    verticalCenter: parent.verticalCenter
                                }
                                Label {
                                    width: parent.width
                                    textFormat: Text.PlainText
                                    text: modelData.title
                                    font.pixelSize: Theme.fontSizeSmall
                                    truncationMode: TruncationMode.Fade
                                    highlighted: item.highlighted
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
        }
        ViewPlaceholder {
            enabled: page.widgets.length === 0 && !page.busy
            text: page.error !== "" ? page.error : qsTrId("cloudy-files-empty")
        }
        PageBusyIndicator { running: page.busy && page.widgets.length === 0 }
        VerticalScrollDecorator {}
    }
}
