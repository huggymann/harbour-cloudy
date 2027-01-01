// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0

Dialog {
    readonly property int limit: parseInt(field.text, 10) || 0
    property alias start: field.text
    canAccept: field.acceptableInput
    Column {
        width: parent.width
        DialogHeader {}
        TextField {
            id: field
            width: parent.width
            focus: true
            inputMethodHints: Qt.ImhDigitsOnly
            validator: IntValidator { bottom: 1; top: 999999 }
            //% "Number of downloads"
            label: qsTrId("cloudy-share-limit-number")
            placeholderText: label
            EnterKey.enabled: canAccept
            EnterKey.iconSource: "image://theme/icon-m-enter-accept"
            EnterKey.onClicked: accept()
        }
    }
}
