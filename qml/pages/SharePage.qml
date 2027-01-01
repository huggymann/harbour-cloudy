// SPDX-License-Identifier: GPL-3.0-only
// The shares of one file or folder: public links, and people and groups.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    property var entry
    property var shares: []
    property bool busy: true
    readonly property string api: "apps/files_sharing/api/v1/shares"

    function load() {
        cloud.ocs(page, "GET", api, { path: entry.path, reshares: "true" }, function(error, data) {
            busy = false
            app.report(error)
            if (!error) shares = data
        })
    }
    function done(error) {
        app.report(error)
        load()
        if (!error) cloud.folderChanged(entry.path.substring(0, entry.path.lastIndexOf("/")) || "/")
    }
    function update(share, values) {
        cloud.ocs(page, "PUT", api + "/" + share.id, values, done)
    }

    Component.onCompleted: load()

    SilicaListView {
        anchors.fill: parent
        model: page.shares
        header: PageHeader {
            //% "Sharing"
            title: qsTrId("cloudy-share-title")
            description: page.entry.name
        }
        PullDownMenu {
            busy: page.busy
            MenuItem {
                //% "Share with people"
                text: qsTrId("cloudy-share-people")
                onClicked: pageStack.push(Qt.resolvedUrl("SharePeoplePage.qml"), { entry: page.entry })
                    .chosen.connect(function(type, id) {
                        // Read only; more can be allowed afterwards.
                        cloud.ocs(page, "POST", page.api, { path: page.entry.path, shareType: type, shareWith: id, permissions: 1 }, page.done)
                    })
            }
            MenuItem {
                //% "Create link"
                text: qsTrId("cloudy-share-newlink")
                onClicked: cloud.ocs(page, "POST", page.api, { path: page.entry.path, shareType: 3 }, page.done)
            }
        }
        delegate: ListItem {
            id: item
            readonly property bool link: modelData.share_type === 3
            readonly property bool canEdit: (modelData.permissions & 2) !== 0
            readonly property string info: {
                var parts = [canEdit
                             //% "Can edit"
                             ? qsTrId("cloudy-share-canedit")
                             //% "Read only"
                             : qsTrId("cloudy-share-readonly")]
                //% "password"
                if (modelData.password) parts.push(qsTrId("cloudy-share-haspassword"))
                //% "until %1"
                if (modelData.expiration) parts.push(qsTrId("cloudy-share-until").arg(modelData.expiration.substring(0, 10)))
                return parts.join(" · ")
            }
            contentHeight: Theme.itemSizeMedium
            onClicked: openMenu()
            menu: ContextMenu {
                MenuItem {
                    visible: item.link
                    //% "Copy link"
                    text: qsTrId("cloudy-share-copy")
                    onClicked: {
                        Clipboard.text = modelData.url
                        //% "Link copied"
                        app.report(qsTrId("cloudy-share-copied"))
                    }
                }
                MenuItem {
                    text: item.canEdit
                          //% "Make read only"
                          ? qsTrId("cloudy-share-makeread")
                          //% "Allow editing"
                          : qsTrId("cloudy-share-allowedit")
                    // read 1, change 2, create 4, delete 8, share 16 (stays as it is)
                    onClicked: page.update(modelData, { permissions: (item.canEdit ? 1 : page.entry.isDir ? 15 : 3)
                                                                     | (item.link ? 0 : modelData.permissions & 16) })
                }
                MenuItem {
                    visible: item.link || modelData.share_type === 4
                    text: modelData.password
                          //% "Remove password"
                          ? qsTrId("cloudy-share-nopassword")
                          //% "Set password"
                          : qsTrId("cloudy-share-setpassword")
                    onClicked: {
                        var share = modelData
                        if (share.password) {
                            page.update(share, { password: "" })
                            return
                        }
                        var dialog = pageStack.push(Qt.resolvedUrl("PasswordDialog.qml"))
                        dialog.accepted.connect(function() { page.update(share, { password: dialog.password }) })
                    }
                }
                MenuItem {
                    text: modelData.expiration
                          //% "Remove expiry date"
                          ? qsTrId("cloudy-share-noexpiry")
                          //% "Set expiry date"
                          : qsTrId("cloudy-share-setexpiry")
                    onClicked: {
                        var share = modelData
                        if (share.expiration) {
                            page.update(share, { expireDate: "" })
                            return
                        }
                        var dialog = pageStack.push("Sailfish.Silica.DatePickerDialog", { date: new Date(Date.now() + 7 * 86400000) })
                        dialog.accepted.connect(function() {
                            page.update(share, { expireDate: Qt.formatDate(dialog.date, "yyyy-MM-dd") })
                        })
                    }
                }
                MenuItem {
                    //% "Stop sharing"
                    text: qsTrId("cloudy-share-delete")
                    onClicked: {
                        var id = modelData.id
                        item.remorseAction(text, function() { cloud.ocs(page, "DELETE", page.api + "/" + id, {}, page.done) })
                    }
                }
            }
            Icon {
                id: icon
                x: Theme.horizontalPageMargin
                anchors.verticalCenter: parent.verticalCenter
                source: "image://theme/" + (item.link ? "icon-m-link" : modelData.share_type === 1 ? "icon-m-people"
                                            : modelData.share_type === 4 ? "icon-m-mail" : "icon-m-person")
                highlighted: item.highlighted
            }
            Column {
                anchors {
                    left: icon.right
                    leftMargin: Theme.paddingMedium
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: item.link ? (modelData.label
                                       //% "Public link"
                                       || qsTrId("cloudy-share-link")) : modelData.share_with_displayname
                    truncationMode: TruncationMode.Fade
                    highlighted: item.highlighted
                }
                Label {
                    width: parent.width
                    text: item.info
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: Theme.secondaryColor
                }
            }
        }
        ViewPlaceholder {
            enabled: page.shares.length === 0 && !page.busy
            //% "Not shared"
            text: qsTrId("cloudy-share-none")
            //% "Pull down to create a link or share with people"
            hintText: qsTrId("cloudy-share-none-hint")
        }
        VerticalScrollDecorator {}
    }
}
