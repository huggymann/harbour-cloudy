// SPDX-License-Identifier: GPL-3.0-only
// Everything shared by or with the user.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    property int waiting

    function load() {
        if (waiting > 0) return // or its answers would be in the list twice
        list.clear()
        fetch("true")
    }
    function fetch(withMe) {
        ++waiting
        cloud.ocs(page, "GET", "apps/files_sharing/api/v1/shares", { shared_with_me: withMe }, function(error, data) {
            --waiting
            app.report(error)
            var seen = {}
            for (var i = 0; !error && i < data.length; ++i) {
                var path = withMe === "true" ? data[i].file_target : data[i].path
                if (seen[path]) continue
                seen[path] = true
                list.append({ path: path, folder: data[i].item_type === "folder", withMe: withMe === "true",
                              who: withMe === "true" ? data[i].displayname_owner : (data[i].share_with_displayname || "") })
            }
            // One after the other: no row moves under the finger because the first answer came second.
            if (withMe === "true") fetch("false")
        })
    }
    Component.onCompleted: load()

    ListModel { id: list }
    SilicaListView {
        anchors.fill: parent
        model: list
        header: PageHeader { title: qsTrId("cloudy-menu-shared") }
        section.property: "withMe"
        section.delegate: SectionHeader {
            text: section === "true"
                  //% "Shared with you"
                  ? qsTrId("cloudy-shared-with")
                  //% "Shared by you"
                  : qsTrId("cloudy-shared-by")
        }
        PullDownMenu {
            busy: page.waiting > 0
            MenuItem { text: qsTrId("cloudy-refresh"); onClicked: page.load() }
        }
        delegate: MenuEntry {
            id: item
            menu: model.withMe ? leaveMenu : null
            // Not in the menu: that is gone when the time is up, and a function of its own with it.
            function leave() {
                var path = model.path
                remorseAction(qsTrId("cloudy-share-leaving"), function() {
                    cloud.remove(page, path, function(error) { app.report(error); page.load() })
                })
            }
            Component {
                id: leaveMenu
                ContextMenu {
                    MenuItem {
                        text: qsTrId("cloudy-share-leave")
                        onClicked: item.leave()
                    }
                }
            }
            icon: "image://theme/" + (model.folder ? "icon-m-file-folder" : "icon-m-document")
            text: model.path.substring(model.path.lastIndexOf("/") + 1) + (model.who !== "" ? " · " + model.who : "")
            onClicked: app.openPath(page, model.path)
        }
        ViewPlaceholder {
            enabled: list.count === 0 && page.waiting === 0
            //% "Nothing is shared"
            text: qsTrId("cloudy-shared-none")
        }
        VerticalScrollDecorator {}
    }
}
