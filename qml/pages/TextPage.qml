// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    property var entry
    property string etag
    property string saved
    property string error
    property bool loading: true
    property bool editable
    readonly property bool changed: !loading && area.text !== saved

    backNavigation: !changed

    function save(leave) {
        var text = area.text
        cloud.saveText(page, entry.path, etag, text, function(error, etag) {
            app.report(error)
            if (error)
                return
            page.saved = text
            page.etag = etag
            if (leave)
                pageStack.pop()
        })
    }

    Component.onCompleted: cloud.loadText(page, entry.path, function(error, data) {
        page.error = error
        if (!error) {
            page.etag = data.etag
            page.editable = data.editable && page.entry.permissions.indexOf("W") >= 0
            area.text = data.text
            page.saved = area.text
        }
        page.loading = false
    })

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height

        PullDownMenu {
            enabled: page.changed
            visible: enabled
            MenuItem {
                //% "Discard changes"
                text: qsTrId("cloudy-text-discard")
                onClicked: area.text = page.saved
            }
            MenuItem {
                //% "Save"
                text: qsTrId("cloudy-text-save")
                onClicked: page.save(false)
            }
        }
        Column {
            id: column
            width: parent.width
            PageHeader {
                title: page.entry.name
                //% "Changed. Pull down to save"
                description: page.changed ? qsTrId("cloudy-text-changed") : ""
            }
            TextArea {
                id: area
                width: parent.width
                visible: !page.loading && page.error === ""
                readOnly: !page.editable
                labelVisible: false
                inputMethodHints: Qt.ImhNoAutoUppercase
                background: null
            }
        }
        ViewPlaceholder { enabled: page.error !== ""; text: page.error }
        VerticalScrollDecorator {}
    }
    PageBusyIndicator { running: page.loading }
}
