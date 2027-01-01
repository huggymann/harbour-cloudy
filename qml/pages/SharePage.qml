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
    function createLink(values) {
        values.path = entry.path
        values.shareType = 3
        var rules = cloud.capabilities.files_sharing && cloud.capabilities.files_sharing["public"]
        if (rules && rules.password && rules.password.enforced) { // the server would refuse it
            var dialog = pageStack.push(Qt.resolvedUrl("PasswordDialog.qml"))
            dialog.accepted.connect(function() {
                values.password = dialog.password
                cloud.ocs(page, "POST", api, values, done)
            })
        } else {
            cloud.ocs(page, "POST", api, values, done)
        }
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
                visible: page.entry.isDir && page.entry.permissions.indexOf("C") >= 0
                //% "Request files"
                text: qsTrId("cloudy-share-request")
                onClicked: page.createLink({ permissions: 4 }) // create only: nobody sees what is there
            }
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
                onClicked: page.createLink({})
            }
        }
        delegate: ListItem {
            id: item
            readonly property bool link: modelData.share_type === 3
            readonly property int rights: modelData.permissions & (page.entry.isDir ? 15 : 3)
            readonly property string title: link ? (modelData.label
                                                    //% "Public link"
                                                    || qsTrId("cloudy-share-link")) : modelData.share_with_displayname
            readonly property string info: {
                var parts = [(rights & 1) === 0 ? qsTrId("cloudy-share-uploadonly")
                             : rights === 1
                             //% "Read only"
                             ? qsTrId("cloudy-share-readonly")
                             : rights === (page.entry.isDir ? 15 : 3)
                             //% "Can edit"
                             ? qsTrId("cloudy-share-canedit") : qsTrId("cloudy-share-custom")]
                //% "password"
                if (modelData.password) parts.push(qsTrId("cloudy-share-haspassword"))
                //% "until %1"
                if (modelData.expiration) parts.push(qsTrId("cloudy-share-until").arg(modelData.expiration.substring(0, 10)))
                return parts.join(" · ")
            }
            contentHeight: Theme.itemSizeMedium
            onClicked: pageStack.push(Qt.resolvedUrl("ShareOptionsPage.qml"), { share: modelData, entry: page.entry, heading: title })
                .changed.connect(function() { page.done("") })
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
                    visible: item.link
                    text: qsTrId("cloudy-share-qr")
                    onClicked: pageStack.push(Qt.resolvedUrl("QrPage.qml"), { name: page.entry.name, link: modelData.url })
                }
                MenuItem {
                    visible: modelData.can_delete !== false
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
                    text: item.title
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
