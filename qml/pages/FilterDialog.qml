// SPDX-License-Identifier: GPL-3.0-only
// What the search is limited to.
import QtQuick 2.6
import Sailfish.Silica 1.0

Dialog {
    id: dialog

    property string type // as FileModel has them
    property int days
    property string folder: "/"

    readonly property var types: ["", "image", "video", "audio", "document", "folder"]
    readonly property var spans: [0, 7, 31, 365]
    // For a line of text about the choice; "" if there is none.
    readonly property string summary: [type === "" ? "" : typeName(type), days === 0 ? "" : daysName(days),
                                       folder === "/" ? "" : folder].filter(function(s) { return s !== "" }).join(" · ")

    function typeName(type) {
        switch (type) {
        //% "Pictures"
        case "image": return qsTrId("cloudy-filter-image")
        //% "Videos"
        case "video": return qsTrId("cloudy-filter-video")
        case "audio": return qsTrId("cloudy-menu-music")
        //% "Documents"
        case "document": return qsTrId("cloudy-filter-document")
        //% "Folders"
        case "folder": return qsTrId("cloudy-filter-dirs")
        }
        return qsTrId("cloudy-filter-all")
    }
    function daysName(days) {
        switch (days) {
        //% "In the last week"
        case 7: return qsTrId("cloudy-filter-week")
        //% "In the last month"
        case 31: return qsTrId("cloudy-filter-month")
        //% "In the last year"
        case 365: return qsTrId("cloudy-filter-year")
        }
        //% "Any time"
        return qsTrId("cloudy-filter-anytime")
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge
        PullDownMenu {
            MenuItem {
                //% "Remove all filters"
                text: qsTrId("cloudy-filter-reset")
                onClicked: {
                    dialog.type = ""
                    dialog.days = 0
                    dialog.folder = "/"
                    dialog.accept()
                }
            }
        }
        Column {
            id: column
            width: parent.width
            DialogHeader {
                //% "Search"
                acceptText: qsTrId("cloudy-menu-search")
                title: qsTrId("cloudy-filter")
            }
            ComboBox {
                //% "Type"
                label: qsTrId("cloudy-filter-type")
                currentIndex: Math.max(0, dialog.types.indexOf(dialog.type))
                menu: ContextMenu {
                    Repeater {
                        model: dialog.types
                        MenuItem { text: dialog.typeName(modelData); onClicked: dialog.type = modelData }
                    }
                }
            }
            ComboBox {
                //% "Changed"
                label: qsTrId("cloudy-filter-changed")
                currentIndex: Math.max(0, dialog.spans.indexOf(dialog.days))
                menu: ContextMenu {
                    Repeater {
                        model: dialog.spans
                        MenuItem { text: dialog.daysName(modelData); onClicked: dialog.days = modelData }
                    }
                }
            }
            ValueButton {
                //% "In the folder"
                label: qsTrId("cloudy-filter-folder")
                //% "All"
                value: dialog.folder === "/" ? qsTrId("cloudy-filter-all") : dialog.folder
                onClicked: {
                    var chooser = pageStack.push(Qt.resolvedUrl("FolderPage.qml"), { heading: label })
                    chooser.picked.connect(function(folder) { dialog.folder = folder })
                }
            }
        }
        VerticalScrollDecorator {}
    }
}
