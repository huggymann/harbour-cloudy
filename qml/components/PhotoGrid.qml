// SPDX-License-Identifier: GPL-3.0-only
// Photos and videos as square tiles below the name of their month, like the Android app's media view.
import QtQuick 2.6
import Sailfish.Silica 1.0

SilicaListView {
    id: grid

    property var files // the FileModel
    property bool selecting
    property var rows: []
    readonly property int columns: Math.max(3, Math.floor(width / (Theme.itemSizeHuge * 1.2)))
    signal opened(int row)
    signal held(int row)

    function fill() {
        var y = contentY - originY
        rows = files.monthRows(columns)
        contentY = originY + Math.max(0, Math.min(y, contentHeight - height))
    }

    onColumnsChanged: fill()
    Component.onCompleted: fill()
    Connections { target: files; onCountChanged: grid.fill() }

    model: rows.length
    cacheBuffer: height
    delegate: Column {
        id: line
        readonly property var row: grid.rows[index] || { first: 0, count: 0 }
        width: grid.width

        SectionHeader {
            visible: !!line.row.day
            text: line.row.day ? Qt.formatDate(line.row.day, "MMMM yyyy") : ""
        }
        Row {
            Repeater {
                model: line.row.count
                BackgroundItem {
                    id: tile
                    readonly property int at: line.row.first + index
                    readonly property var entry: grid.rows && grid.files.get(at)
                    readonly property bool selected: grid.files.selectedCount > 0 && grid.files.isSelected(at)
                    width: grid.width / grid.columns
                    height: width
                    highlighted: down || selected
                    onClicked: grid.selecting ? grid.files.toggleSelected(at) : grid.opened(at)
                    onPressAndHold: grid.held(at)

                    FileIcon { anchors { fill: parent; margins: 1 } entry: tile.entry }
                    Icon {
                        anchors.centerIn: parent
                        visible: /^video\//.test(tile.entry.mime) && tile.entry.hasPreview
                        source: "image://theme/icon-m-play"
                        color: "white"
                    }
                    Rectangle {
                        anchors.fill: parent
                        visible: tile.highlighted
                        color: Theme.rgba(Theme.highlightBackgroundColor, 0.5)
                        Icon { anchors.centerIn: parent; visible: tile.selected; source: "image://theme/icon-m-acknowledge" }
                    }
                }
            }
        }
    }
    VerticalScrollDecorator { flickable: grid }
}
