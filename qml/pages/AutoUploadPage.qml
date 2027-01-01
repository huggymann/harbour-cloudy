// SPDX-License-Identifier: GPL-3.0-only
// The folders whose new files are uploaded by themselves.
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0

Page {
    id: page

    function name(rule) {
        return rule.source === "camera"
                //% "Camera"
                ? qsTrId("cloudy-auto-camera") : rule.source.substring(rule.source.lastIndexOf("/") + 1)
    }
    function open(rule) { return pageStack.push(Qt.resolvedUrl("AutoUploadRulePage.qml"), { ruleId: rule }) }

    SilicaListView {
        anchors.fill: parent
        model: autoUpload.rules
        PullDownMenu {
            MenuItem {
                //% "Add a folder of the phone"
                text: qsTrId("cloudy-auto-add")
                onClicked: pageStack.push(picker)
            }
        }
        header: Column {
            width: parent.width
            PageHeader { title: qsTrId("cloudy-auto-title") }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                //% "New files are uploaded while Cloudy is open. What was added in between is caught up when you open it."
                text: qsTrId("cloudy-auto-hint")
            }
            Item { width: 1; height: Theme.paddingLarge }
        }
        delegate: ListItem {
            id: item
            contentHeight: Theme.itemSizeMedium
            onClicked: page.open(modelData.id)
            menu: modelData.source === "camera" ? null : menu
            // Not in the menu: that is gone when the time is up, and a function of its own with it.
            function remove() {
                var rule = modelData.id
                //% "Remove from this list"
                remorseAction(qsTrId("cloudy-auto-remove"), function() { autoUpload.remove(rule) })
            }
            Component {
                id: menu
                ContextMenu {
                    MenuItem {
                        text: qsTrId("cloudy-auto-remove")
                        onClicked: item.remove()
                    }
                }
            }
            Switch {
                id: toggle
                anchors.verticalCenter: parent.verticalCenter
                automaticCheck: false
                checked: modelData.on
                onClicked: autoUpload.change(modelData.id, "on", !modelData.on)
            }
            Column {
                anchors {
                    left: toggle.right
                    right: parent.right
                    rightMargin: Theme.horizontalPageMargin
                    verticalCenter: parent.verticalCenter
                }
                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: page.name(modelData)
                    truncationMode: TruncationMode.Fade
                    highlighted: item.highlighted
                }
                Label {
                    width: parent.width
                    textFormat: Text.PlainText
                    text: modelData.missing
                          //% "The folder is not on the phone now"
                          ? qsTrId("cloudy-auto-missing") : "→ " + modelData.target
                    truncationMode: TruncationMode.Fade
                    font.pixelSize: Theme.fontSizeExtraSmall
                    color: modelData.missing ? Theme.errorColor : Theme.secondaryColor
                }
            }
        }
        VerticalScrollDecorator {}
    }

    Component {
        id: picker
        FolderPickerPage {
            dialogTitle: qsTrId("cloudy-pick")
            showSystemFiles: false
            onSelectedPathChanged: {
                if (selectedPath === "") return
                if (autoUpload.add(selectedPath) === "")
                    //% "This folder is already in the list, or can't be read"
                    app.report(qsTrId("cloudy-auto-taken"))
            }
        }
    }
}
