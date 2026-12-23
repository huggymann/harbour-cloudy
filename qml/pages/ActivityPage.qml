// SPDX-License-Identifier: GPL-3.0-only
// The server's notifications (can be dismissed) and the activity below them.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    property var activity: []
    property bool busy: true
    property string error

    function load() {
        busy = true
        app.checkNotifications()
        cloud.ocs(page, "GET", "apps/activity/api/v2/activity", { limit: 100 }, function(error, data) {
            busy = false
            page.error = error
            if (!error && data) activity = data
        })
    }
    Component.onCompleted: load()

    Connections {
        target: app // the header grew: show it from its top
        onNotificationsChanged: if (list.contentY < Theme.itemSizeLarge) list.positionViewAtBeginning()
    }
    SilicaListView {
        id: list
        anchors.fill: parent
        onCountChanged: positionViewAtBeginning()
        model: page.activity
        header: Column {
            width: parent.width
            PageHeader { title: qsTrId("cloudy-menu-activity") }
            Repeater {
                model: app.notifications
                ListItem {
                    id: note
                    contentHeight: noteColumn.height + 2 * Theme.paddingMedium
                    onClicked: openMenu()
                    menu: ContextMenu {
                        MenuItem {
                            visible: /^https?:\/\//.test(modelData.link)
                            //% "Open in the browser"
                            text: qsTrId("cloudy-open-browser")
                            onClicked: Qt.openUrlExternally(modelData.link)
                        }
                        MenuItem {
                            //% "Dismiss"
                            text: qsTrId("cloudy-notification-dismiss")
                            onClicked: cloud.ocs(page, "DELETE", "apps/notifications/api/v2/notifications/" + modelData.notification_id,
                                                 {}, function(error) { app.report(error); app.checkNotifications() })
                        }
                    }
                    Rectangle { width: Theme.paddingSmall; height: parent.contentHeight; color: app.accent }
                    Column {
                        id: noteColumn
                        x: Theme.horizontalPageMargin
                        y: Theme.paddingMedium
                        width: parent.width - 2 * x
                        Label {
                            width: parent.width
                            wrapMode: Text.Wrap
                            textFormat: Text.PlainText
                            text: modelData.subject
                            highlighted: note.highlighted
                        }
                        Label {
                            width: parent.width
                            wrapMode: Text.Wrap
                            textFormat: Text.PlainText
                            visible: text !== ""
                            text: modelData.message
                            font.pixelSize: Theme.fontSizeSmall
                            color: Theme.secondaryColor
                        }
                    }
                }
            }
        }
        PullDownMenu {
            busy: page.busy
            MenuItem { text: qsTrId("cloudy-refresh"); onClicked: page.load() }
        }
        delegate: ListItem {
            id: item
            contentHeight: column.height + 2 * Theme.paddingMedium
            enabled: modelData.object_type === "files" && modelData.object_name !== ""
            onClicked: app.openPath(page, modelData.object_name)
            Column {
                id: column
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    width: parent.width
                    wrapMode: Text.Wrap
                    textFormat: Text.PlainText
                    font.pixelSize: Theme.fontSizeSmall
                    text: modelData.subject
                    highlighted: item.highlighted
                }
                Label {
                    text: Format.formatDate(new Date(modelData.datetime), Formatter.DurationElapsed)
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
            }
        }
        ViewPlaceholder {
            enabled: page.activity.length === 0 && !page.busy
            //% "No activity"
            text: page.error !== "" ? page.error : qsTrId("cloudy-activity-none")
        }
        VerticalScrollDecorator {}
    }
}
