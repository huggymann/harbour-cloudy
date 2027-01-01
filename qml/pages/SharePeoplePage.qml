// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    property var entry
    property string query
    property var people: []
    signal chosen(int type, string id)

    function search() {
        var asked = query
        cloud.ocs(page, "GET", "apps/files_sharing/api/v1/sharees",
                  { search: asked, itemType: entry.isDir ? "folder" : "file", perPage: 25 }, function(error, data) {
            app.report(error)
            if (error || asked !== query) return
            var found = []
            var kinds = ["users", "groups", "emails"]
            for (var k = 0; k < kinds.length; ++k)
                found = found.concat((data.exact && data.exact[kinds[k]]) || [], data[kinds[k]] || [])
            people = found
        })
    }

    Timer { id: delay; interval: 400; onTriggered: page.search() }

    SilicaListView {
        anchors.fill: parent
        model: page.people
        currentIndex: -1
        header: SearchField {
            width: parent.width
            //% "Name, group or e-mail"
            placeholderText: qsTrId("cloudy-share-search")
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            Component.onCompleted: forceActiveFocus()
            onTextChanged: { page.query = text.trim(); delay.restart() }
        }
        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeSmall
            onClicked: { page.chosen(modelData.value.shareType, modelData.value.shareWith); pageStack.pop() }
            Avatar {
                id: avatar
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                user: modelData.value.shareType === 0 ? modelData.value.shareWith : ""
                name: modelData.label
            }
            Label {
                anchors {
                    left: avatar.right
                    leftMargin: Theme.paddingMedium
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                textFormat: Text.PlainText
                text: modelData.label
                truncationMode: TruncationMode.Fade
                highlighted: item.highlighted
            }
        }
        VerticalScrollDecorator {}
    }
}
