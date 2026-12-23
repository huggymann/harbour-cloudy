// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    property var entry
    property var comments: []

    function load() {
        cloud.comments(page, entry.fileId, function(error, data) {
            app.report(error)
            if (!error) comments = data
        })
    }
    Component.onCompleted: load()

    SilicaListView {
        anchors { fill: parent; bottomMargin: field.height }
        clip: true
        model: page.comments
        header: PageHeader {
            //% "Comments"
            title: qsTrId("cloudy-comments-title")
            description: page.entry.name
        }
        delegate: Item {
            width: parent.width
            height: column.height + 2 * Theme.paddingMedium
            Avatar { id: avatar; x: Theme.horizontalPageMargin; y: Theme.paddingMedium; user: modelData.user; name: modelData.author }
            Column {
                id: column
                y: Theme.paddingMedium
                anchors { left: avatar.right; leftMargin: Theme.paddingMedium; right: parent.right; rightMargin: Theme.horizontalPageMargin }
                Label {
                    width: parent.width
                    text: modelData.author + " · " + Format.formatDate(modelData.date, Formatter.DurationElapsed)
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                    truncationMode: TruncationMode.Fade
                }
                Label { width: parent.width; text: modelData.text; textFormat: Text.PlainText; wrapMode: Text.Wrap }
            }
        }
        VerticalScrollDecorator {}
    }
    TextField {
        id: field
        anchors.bottom: parent.bottom
        width: parent.width
        //% "Write a comment"
        placeholderText: qsTrId("cloudy-comments-write")
        labelVisible: false
        EnterKey.enabled: text.trim() !== ""
        EnterKey.iconSource: "image://theme/icon-m-send"
        EnterKey.onClicked: cloud.addComment(page, page.entry.fileId, text.trim(), function(error) {
            app.report(error)
            if (!error) { field.text = ""; page.load() }
        })
    }
}
