// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0
import harbour.cloudy 1.0
import "../components"

Page {
    FileModel { id: results; view: "search" }
    Timer { id: delay; interval: 500; onTriggered: results.refresh() }

    SilicaListView {
        anchors.fill: parent
        model: results
        currentIndex: -1 // keeps the focus in the field
        header: SearchField {
            width: parent.width
            //% "Search all files"
            placeholderText: qsTrId("cloudy-search-placeholder")
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
            Component.onCompleted: forceActiveFocus()
            onTextChanged: { results.query = text; delay.restart() }
            EnterKey.iconSource: "image://theme/icon-m-enter-close"
            EnterKey.onClicked: focus = false
        }
        delegate: ListItem {
            contentHeight: Theme.itemSizeMedium
            onClicked: pageStack.push(Qt.resolvedUrl(model.entry.isDir ? "FilesPage.qml" : "DetailsPage.qml"),
                                      model.entry.isDir ? { path: model.entry.path, title: model.entry.name }
                                                        : { entry: model.entry })
            FileItem { anchors.fill: parent; entry: model.entry; showFolder: true; highlighted: parent.highlighted }
        }
        ViewPlaceholder {
            enabled: results.count === 0 && !results.busy && results.query.trim() !== "" && !delay.running
            //% "Nothing found"
            text: results.error !== "" ? results.error : qsTrId("cloudy-search-empty")
        }
        VerticalScrollDecorator {}
    }
}
