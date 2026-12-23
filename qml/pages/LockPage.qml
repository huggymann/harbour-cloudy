// SPDX-License-Identifier: GPL-3.0-only
// Asks for the PIN, or with `choose` for a new one.
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    readonly property bool isLock: !choose
    property bool choose
    property bool wrong

    backNavigation: choose

    Column {
        width: parent.width
        PageHeader {
            title: page.choose
                   //% "New PIN"
                   ? qsTrId("cloudy-lock-new")
                   //% "Cloudy is locked"
                   : qsTrId("cloudy-lock-title")
        }
        PasswordField {
            id: field
            enabled: !pause.running
            //% "Wrong PIN"
            label: page.wrong ? qsTrId("cloudy-lock-wrong")
                   //% "PIN, at least 4 digits"
                   : page.choose ? qsTrId("cloudy-lock-digits")
                   //% "PIN"
                   : qsTrId("cloudy-lock-pin")
            placeholderText: label
            errorHighlight: page.wrong
            inputMethodHints: Qt.ImhDigitsOnly
            validator: RegExpValidator { regExp: /[0-9]{4,}/ }
            EnterKey.enabled: acceptableInput
            EnterKey.iconSource: "image://theme/icon-m-enter-accept"
            EnterKey.onClicked: {
                if (page.choose) {
                    settings.setPin(text)
                    pageStack.pop()
                } else if (settings.checkPin(text)) {
                    pageStack.pop(undefined, PageStackAction.Immediate)
                } else {
                    page.wrong = true
                    text = ""
                    pause.start()
                }
            }
        }
    }
    Timer { id: pause; interval: 2000; onTriggered: field.forceActiveFocus() }
    onStatusChanged: if (status === PageStatus.Active) field.forceActiveFocus()
}
