// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0
import harbour.cloudy 1.0
import "../components"

Page {
    id: page

    readonly property bool isSearch: true

    property string filters // in words

    function filter() {
        var dialog = pageStack.push(Qt.resolvedUrl("FilterDialog.qml"),
                                    { type: results.type, days: results.days, folder: results.path })
        dialog.accepted.connect(function() {
            results.type = dialog.type
            results.days = dialog.days
            results.path = dialog.folder
            filters = dialog.summary
            search()
        })
    }
    function search() {
        results.limit = 100
        results.refresh()
    }

    FileModel { id: results; view: "search" }
    Timer { id: delay; interval: 500; onTriggered: page.search() }

    SilicaListView {
        anchors.fill: parent
        model: results
        currentIndex: -1 // keeps the focus in the field
        onAtYEndChanged: if (atYEnd && results.more && !results.busy) { results.limit += 100; results.refresh() }
        header: Column {
            width: parent.width
            SearchField {
                width: parent.width
                //% "Search all files"
                placeholderText: qsTrId("cloudy-search-placeholder")
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                Component.onCompleted: forceActiveFocus()
                onTextChanged: { results.query = text; delay.restart() }
                EnterKey.iconSource: "image://theme/icon-m-enter-close"
                EnterKey.onClicked: focus = false
            }
            ValueButton {
                //% "Filter"
                label: qsTrId("cloudy-filter")
                value: page.filters || qsTrId("cloudy-auto-dates-none")
                onClicked: page.filter()
            }
        }
        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeMedium
            onClicked: model.entry.isDir
                       ? pageStack.push(Qt.resolvedUrl("FilesPage.qml"), { path: model.entry.path, title: model.entry.name })
                       : app.view(model.entry)
            FileItem { anchors.fill: parent; entry: model.entry; showFolder: true; highlighted: item.highlighted }
        }
        ViewPlaceholder {
            enabled: results.count === 0 && !results.busy && (results.query.trim() !== "" || results.type !== "" || results.days > 0) && !delay.running
            //% "Nothing found"
            text: results.error !== "" ? results.error : qsTrId("cloudy-search-empty")
        }
        VerticalScrollDecorator {}
    }
}
