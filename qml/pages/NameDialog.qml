// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0

Dialog {
    property alias title: header.title
    property string name

    canAccept: field.acceptableInput && field.text.trim() !== "." && field.text.trim() !== ".."
    onDone: name = field.text.trim()

    Column {
        width: parent.width
        DialogHeader { id: header }
        TextField {
            id: field
            width: parent.width
            //% "Name"
            label: qsTrId("cloudy-name")
            validator: RegExpValidator { regExp: /[^\/\\]*[^\/\\\s][^\/\\]*/ }
            EnterKey.enabled: canAccept
            EnterKey.iconSource: "image://theme/icon-m-enter-accept"
            EnterKey.onClicked: accept()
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
