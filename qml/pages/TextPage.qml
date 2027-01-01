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
    property bool crlf // line endings of Windows, which the editor doesn't know
    property bool fragile // the editor would change more than the user does
    property bool saving
    readonly property bool changed: !loading && area.text !== saved

    backNavigation: !changed

    function save() {
        var text = area.text
        saving = true
        cloud.saveText(page, entry.path, etag, text, crlf, function(error, etag) {
            saving = false
            app.report(error)
            if (error)
                return
            page.saved = text
            page.etag = etag
        })
    }

    Component.onCompleted: cloud.loadText(page, entry.path, function(error, data) {
        page.error = error
        if (!error) {
            page.etag = data.etag
            page.crlf = data.crlf
            area.text = data.text
            page.saved = area.text
            page.fragile = !data.editable || area.text !== data.text
            page.editable = !page.fragile && page.etag !== "" && page.entry.permissions.indexOf("W") >= 0
        }
        page.loading = false
    })

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height

        PullDownMenu {
            enabled: page.changed && !page.saving
            visible: enabled
            MenuItem {
                //% "Discard changes"
                text: qsTrId("cloudy-text-discard")
                onClicked: area.text = page.saved
            }
            MenuItem {
                //% "Save"
                text: qsTrId("cloudy-text-save")
                onClicked: page.save()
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
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: page.fragile
                //% "Read only: saving would change special characters or line endings in this file"
                text: qsTrId("cloudy-text-fragile")
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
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
