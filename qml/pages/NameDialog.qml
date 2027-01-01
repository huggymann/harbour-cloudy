// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0

Dialog {
    property alias title: header.title
    property string name
    property bool choice // for something new: a folder or a text file
    readonly property bool textFile: choice && kind.currentIndex === 1

    canAccept: field.acceptableInput && field.text.trim() !== "." && field.text.trim() !== ".."
    onDone: {
        name = field.text.trim()
        if (textFile && name.indexOf(".") < 0)
            name += ".txt"
    }

    Column {
        width: parent.width
        DialogHeader { id: header }
        TextField {
            id: field
            width: parent.width
            //% "Name"
            label: qsTrId("cloudy-name")
            placeholderText: label
            validator: RegExpValidator { regExp: /[^\/\\]*[^\/\\\s][^\/\\]*/ }
            EnterKey.enabled: canAccept
            EnterKey.iconSource: "image://theme/icon-m-enter-accept"
            EnterKey.onClicked: accept()
        }
        ComboBox {
            id: kind
            visible: choice
            label: qsTrId("cloudy-details-type")
            menu: ContextMenu {
                MenuItem { text: qsTrId("cloudy-details-folder") }
                MenuItem {
                    //% "Text file"
                    text: qsTrId("cloudy-files-textfile")
                }
            }
        }
    }
    onOpened: {
        field.text = name
        field.forceActiveFocus()
        // The name without its extension is what people change.
        var dot = name.lastIndexOf(".")
        field.select(0, dot >= 0 ? dot : name.length)
    }
}
