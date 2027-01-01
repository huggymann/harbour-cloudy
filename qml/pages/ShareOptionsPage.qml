// SPDX-License-Identifier: GPL-3.0-only
// What the people of one share, or anybody with its link, may do.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    property var share
    property var entry
    property string heading
    property bool busy
    property var limit: null // {limit, count}: how often the link may be used for a download
    property bool picking    // single permissions, even if they are those of a simple choice
    signal changed()

    readonly property string api: "apps/files_sharing/api/v1/shares/" + share.id
    readonly property bool link: share.share_type === 3
    readonly property bool outside: link || share.share_type === 4 // e-mail: a link for one person
    readonly property bool inside: share.share_type === 0 || share.share_type === 1
    readonly property bool editable: share.can_edit !== false && !busy
    // read 1, change 2, create 4, delete 8, share 16
    readonly property int all: entry.isDir ? 15 : 3
    readonly property int rights: share.permissions & all
    readonly property var kinds: {
        var list = ["read", "edit"]
        if (entry.isDir && outside && uploads) list.push("request")
        if (entry.isDir) list.push("custom")
        return list
    }
    readonly property string kind: picking ? "custom" : (rights & 1) === 0 ? "request"
                                 : rights === 1 ? "read" : rights === all ? "edit" : "custom"
    readonly property var sharing: cloud.capabilities.files_sharing || {}
    readonly property bool uploads: !(sharing["public"] && sharing["public"].upload_files_drop === false)
    readonly property bool mayLimit: outside && !entry.isDir && !!share.token
                                     && !!cloud.capabilities.downloadlimit && cloud.capabilities.downloadlimit.enabled
    readonly property string limitApi: "apps/files_downloadlimit/api/v1/" + share.token + "/limit"
    readonly property var attributes: share.attributes ? JSON.parse(share.attributes) : []
    readonly property bool downloads: !attributes.some(function(a) {
        return a.scope === "permissions" && a.key === "download" && (a.value === false || a.enabled === false)
    })

    function update(values) {
        busy = true
        cloud.ocs(page, "PUT", api, values, function(error, data) {
            busy = false
            app.report(error)
            if (!error) share = data
            choice.show() // what was chosen may not have been accepted
            changed()
        })
    }
    function setRights(value) {
        update({ permissions: value | (outside ? 0 : share.permissions & 16) })
    }
    function toggle(right) {
        picking = true
        setRights(rights ^ right)
    }
    function setDownloads(on) {
        // All attributes are replaced: the others have to go along.
        var list = attributes.filter(function(a) { return a.scope !== "permissions" || a.key !== "download" })
        list.push({ scope: "permissions", key: "download", value: on })
        update({ attributes: JSON.stringify(list) })
    }
    function loadLimit() {
        if (!mayLimit) return
        cloud.ocs(page, "GET", limitApi, {}, function(error, data) { if (!error) limit = data })
    }
    function setLimit(number) {
        busy = true
        cloud.ocs(page, number ? "PUT" : "DELETE", limitApi, number ? { limit: number } : {}, function(error) {
            busy = false
            app.report(error)
            loadLimit()
        })
    }

    Component.onCompleted: loadLimit()

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge
        PullDownMenu {
            busy: page.busy
            visible: page.share.can_delete !== false
            MenuItem {
                text: qsTrId("cloudy-share-delete")
                onClicked: Remorse.popupAction(page, text, function() {
                    cloud.ocs(page, "DELETE", page.api, {}, function(error) {
                        app.report(error)
                        page.changed()
                        if (!error && pageStack.currentPage === page) pageStack.pop()
                    })
                })
            }
        }
        Column {
            id: column
            width: parent.width
            PageHeader { title: page.heading; description: page.entry.name }
            ComboBox {
                id: choice
                function show() { currentIndex = Qt.binding(function() { return page.kinds.indexOf(page.kind) }) }
                //% "Permission"
                label: qsTrId("cloudy-share-permission")
                enabled: page.editable
                description: page.kind === "request"
                             //% "Others can upload files, but not see what is in the folder"
                             ? qsTrId("cloudy-share-request-hint") : ""
                Component.onCompleted: show()
                menu: ContextMenu {
                    Repeater {
                        model: page.kinds
                        MenuItem {
                            text: modelData === "read" ? qsTrId("cloudy-share-readonly")
                                : modelData === "edit" ? qsTrId("cloudy-share-canedit")
                                  //% "Only upload"
                                : modelData === "request" ? qsTrId("cloudy-share-uploadonly")
                                  //% "Custom"
                                : qsTrId("cloudy-share-custom")
                            onClicked: {
                                page.picking = modelData === "custom"
                                if (modelData === "custom") {
                                    if ((page.rights & 1) === 0) page.setRights(5) // to choose from: reading is part of it
                                    else choice.show()
                                } else {
                                    page.setRights(modelData === "read" ? 1 : modelData === "edit" ? page.all : 4)
                                }
                            }
                        }
                    }
                }
            }
            Column {
                width: parent.width
                visible: page.kind === "custom"
                Repeater {
                    model: [
                        //% "Upload and create"
                        { right: 4, text: qsTrId("cloudy-share-create") },
                        //% "Change files"
                        { right: 2, text: qsTrId("cloudy-share-change") },
                        //% "Delete files"
                        { right: 8, text: qsTrId("cloudy-share-erase") }
                    ]
                    TextSwitch {
                        text: modelData.text
                        enabled: page.editable
                        automaticCheck: false
                        checked: (page.rights & modelData.right) !== 0
                        onClicked: page.toggle(modelData.right)
                    }
                }
            }
            TextSwitch {
                visible: page.inside && page.sharing.resharing !== false
                //% "Share with others"
                text: qsTrId("cloudy-share-reshare")
                enabled: page.editable
                automaticCheck: false
                checked: (page.share.permissions & 16) !== 0
                onClicked: page.update({ permissions: page.share.permissions ^ 16 })
            }
            TextSwitch {
                visible: page.inside
                //% "Download"
                text: qsTrId("cloudy-details-download")
                //% "Without it, files can only be viewed on the web page"
                description: qsTrId("cloudy-share-download-hint")
                enabled: page.editable
                automaticCheck: false
                checked: page.downloads
                onClicked: page.setDownloads(!page.downloads)
            }
            TextSwitch {
                visible: page.outside && page.kind !== "request"
                //% "Hide download"
                text: qsTrId("cloudy-share-hide")
                //% "The web page has no button for it. Who knows how can still save the files."
                description: qsTrId("cloudy-share-hide-hint")
                enabled: page.editable
                automaticCheck: false
                checked: !!page.share.hide_download
                onClicked: page.update({ hideDownload: page.share.hide_download ? "false" : "true" })
            }
            TextSwitch {
                visible: page.mayLimit
                //% "Limit downloads"
                text: qsTrId("cloudy-share-limit")
                description: page.limit && page.limit.limit
                             //% "%1 of %2 used"
                             ? qsTrId("cloudy-share-limit-used").arg(page.limit.count).arg(page.limit.limit)
                             //% "After the last one the server deletes the link"
                             : qsTrId("cloudy-share-limit-hint")
                enabled: page.editable
                automaticCheck: false
                checked: !!page.limit && !!page.limit.limit
                onClicked: {
                    if (checked) {
                        page.setLimit(0)
                        return
                    }
                    var preset = cloud.capabilities.downloadlimit["default-limit"]
                    var dialog = pageStack.push(Qt.resolvedUrl("LimitDialog.qml"), { start: preset > 0 ? preset : "" })
                    dialog.accepted.connect(function() { page.setLimit(dialog.limit) })
                }
            }
            TextSwitch {
                visible: page.outside
                text: qsTrId("cloudy-password")
                enabled: page.editable
                automaticCheck: false
                checked: !!page.share.password
                onClicked: {
                    if (checked) {
                        page.update({ password: "" })
                        return
                    }
                    var dialog = pageStack.push(Qt.resolvedUrl("PasswordDialog.qml"))
                    dialog.accepted.connect(function() { page.update({ password: dialog.password }) })
                }
            }
            TextSwitch {
                //% "Expiry date"
                text: qsTrId("cloudy-share-expiry")
                description: page.share.expiration // as a local date: JavaScript would read it as UTC
                             ? Format.formatDate(Date.fromLocaleDateString(Qt.locale("C"), page.share.expiration.substring(0, 10),
                                                                           "yyyy-MM-dd"), Formatter.DateLong) : ""
                enabled: page.editable
                automaticCheck: false
                checked: !!page.share.expiration
                onClicked: {
                    if (checked) {
                        page.update({ expireDate: "" })
                        return
                    }
                    var dialog = pageStack.push("Sailfish.Silica.DatePickerDialog", { date: new Date(Date.now() + 7 * 86400000) })
                    dialog.accepted.connect(function() {
                        page.update({ expireDate: Qt.formatDate(dialog.date, "yyyy-MM-dd") })
                    })
                }
            }
            ValueButton {
                //% "Note to the recipient"
                label: qsTrId("cloudy-share-note")
                value: page.share.note || qsTrId("cloudy-auto-dates-none")
                enabled: page.editable
                onClicked: {
                    var dialog = pageStack.push(Qt.resolvedUrl("NoteDialog.qml"), { note: page.share.note || "" })
                    dialog.accepted.connect(function() {
                        if (dialog.note.trim() !== (page.share.note || "")) page.update({ note: dialog.note.trim() })
                    })
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
