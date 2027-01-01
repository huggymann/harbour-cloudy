// SPDX-License-Identifier: GPL-3.0-only
// Where the new files of one folder go.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    property string ruleId
    readonly property var rule: {
        var all = autoUpload.rules
        for (var i = 0; i < all.length; ++i)
            if (all[i].id === ruleId) return all[i]
        return { source: "", target: "", dates: "", on: false }
    }
    property var older: ({ count: 0, size: 0, running: false })
    onRuleChanged: older = autoUpload.older(ruleId)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge
        Column {
            id: column
            width: parent.width
            PageHeader {
                title: page.rule.source === "camera" ? qsTrId("cloudy-auto-camera")
                                                     : page.rule.source.substring(page.rule.source.lastIndexOf("/") + 1)
                description: page.rule.source === "camera"
                             //% "Photos and videos, also on the memory card"
                             ? qsTrId("cloudy-auto-camera-what") : page.rule.source
            }
            TextSwitch {
                //% "Upload new files"
                text: qsTrId("cloudy-auto-on")
                description: page.rule.source === "camera" ? ""
                             //% "Every file in this folder, but not in folders inside it"
                             : qsTrId("cloudy-auto-on-hint")
                automaticCheck: false
                checked: page.rule.on
                onClicked: autoUpload.change(page.ruleId, "on", !page.rule.on)
            }
            ValueButton {
                //% "Folder on the server"
                label: qsTrId("cloudy-auto-target")
                value: page.rule.target
                onClicked: {
                    var chooser = pageStack.push(Qt.resolvedUrl("FolderPage.qml"), { heading: label })
                    chooser.picked.connect(function(folder) { autoUpload.change(page.ruleId, "target", folder) })
                }
            }
            ComboBox {
                readonly property var values: ["", "year", "month"]
                //% "Folders by date"
                label: qsTrId("cloudy-auto-dates")
                //% "By the date of the file. Applies to what is uploaded from now on."
                description: qsTrId("cloudy-auto-dates-hint")
                currentIndex: Math.max(0, values.indexOf(page.rule.dates))
                menu: ContextMenu {
                    MenuItem {
                        //% "None"
                        text: qsTrId("cloudy-auto-dates-none")
                        onClicked: autoUpload.change(page.ruleId, "dates", "")
                    }
                    MenuItem {
                        //% "Year (%1)"
                        text: qsTrId("cloudy-auto-dates-year").arg(Qt.formatDate(new Date(), "yyyy"))
                        onClicked: autoUpload.change(page.ruleId, "dates", "year")
                    }
                    MenuItem {
                        //% "Year and month (%1)"
                        text: qsTrId("cloudy-auto-dates-month").arg(Qt.formatDate(new Date(), "yyyy/MM"))
                        onClicked: autoUpload.change(page.ruleId, "dates", "month")
                    }
                }
            }
            SectionHeader {
                //% "Older files"
                text: qsTrId("cloudy-auto-older")
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                text: !page.rule.on
                      //% "Switch the upload on first."
                      ? qsTrId("cloudy-auto-older-off")
                      : page.older.count === 0
                        //% "There are no files from before."
                        ? qsTrId("cloudy-auto-older-none")
                        : (page.older.running
                           //% "%n older file(s) to go"
                           ? qsTrId("cloudy-auto-older-running", page.older.count)
                           //% "%n file(s) from before you switched it on. Files that are there already are not sent again."
                           : qsTrId("cloudy-auto-older-count", page.older.count)) + " (" + Format.formatFileSize(page.older.size) + ")"
            }
            Item { width: 1; height: Theme.paddingLarge }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                preferredWidth: Theme.buttonWidthLarge
                visible: page.rule.on && page.older.count > 0 && !page.older.running
                //% "Upload them too"
                text: qsTrId("cloudy-auto-older-start")
                onClicked: autoUpload.uploadOlder(page.ruleId)
            }
        }
        VerticalScrollDecorator {}
    }
}
