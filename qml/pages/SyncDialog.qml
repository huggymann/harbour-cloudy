// SPDX-License-Identifier: GPL-3.0-only
// A new synchronised folder: where on the phone, and in which directions.
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Pickers 1.0
import "../components"

Dialog {
    id: dialog

    property string remote
    property string local: folderSync.suggested(remote)
    property bool both

    canAccept: local !== ""
    onAccepted: {
        var error = folderSync.add(remote, local, both)
        if (error !== "") app.report(error)
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge
        Column {
            id: column
            width: parent.width
            DialogHeader {
                //% "Synchronise"
                acceptText: qsTrId("cloudy-sync-start")
                title: dialog.remote
            }
            ValueButton {
                //% "Folder on the phone"
                label: qsTrId("cloudy-sync-local")
                value: dialog.local.replace(StandardPaths.home + "/", "")
                //% "It is created if it isn't there. Files that are in it already stay."
                description: qsTrId("cloudy-sync-local-hint")
                onClicked: pageStack.push(picker)
            }
            SyncDirection { both: dialog.both; onChosen: dialog.both = both }
        }
        VerticalScrollDecorator {}
    }

    Component {
        id: picker
        FolderPickerPage {
            //% "Select"
            dialogTitle: qsTrId("cloudy-pick") // the text to accept with: has to be short
            showSystemFiles: false
            onSelectedPathChanged: if (selectedPath !== "") dialog.local = selectedPath
        }
    }
}
