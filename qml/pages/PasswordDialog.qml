// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0

Dialog {
    property alias password: field.text
    canAccept: field.text !== ""
    Column {
        width: parent.width
        DialogHeader {}
        PasswordField {
            id: field
            focus: true
            //% "Password"
            label: qsTrId("cloudy-password")
            placeholderText: label
            EnterKey.enabled: canAccept
            EnterKey.iconSource: "image://theme/icon-m-enter-accept"
            EnterKey.onClicked: accept()
        }
    }
}
