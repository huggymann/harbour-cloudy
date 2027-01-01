// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0

Page {
    id: page

    property bool withPassword
    property alias server: address.text
    property string link // the login page the browser was sent to
    readonly property bool busy: accounts.loginState !== ""

    function submit() {
        if (address.text.trim() === "" || busy)
            return
        if (withPassword)
            accounts.loginWithPassword(address.text, user.text, password.text)
        else
            accounts.login(address.text)
    }

    Component.onDestruction: accounts.cancelLogin()
    Connections {
        target: accounts
        onOpenBrowser: page.link = url
        onLoginChanged: if (accounts.certificate.server && page.status === PageStatus.Active) {
            var dialog = pageStack.push(Qt.resolvedUrl("CertificateDialog.qml"), { certificate: accounts.certificate })
            dialog.accepted.connect(page.submit)
        }
    }

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge

        PullDownMenu {
            MenuItem {
                text: page.withPassword
                      //% "Log in with the browser"
                      ? qsTrId("cloudy-login-use-browser")
                      //% "Use an app password"
                      : qsTrId("cloudy-login-use-password")
                enabled: !page.busy
                onClicked: page.withPassword = !page.withPassword
            }
        }

        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge

            PageHeader {
                //% "Log in"
                title: qsTrId("cloudy-login-title")
            }
            Image {
                anchors.horizontalCenter: parent.horizontalCenter
                source: "/usr/share/icons/hicolor/172x172/apps/harbour-cloudy.png"
            }
            TextField {
                id: address
                width: parent.width
                enabled: !page.busy
                //% "Server address"
                label: qsTrId("cloudy-login-server")
                placeholderText: "cloud.example.com"
                inputMethodHints: Qt.ImhUrlCharactersOnly | Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                EnterKey.iconSource: page.withPassword ? "image://theme/icon-m-enter-next" : "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: page.withPassword ? user.forceActiveFocus() : page.submit()
            }
            TextField {
                id: user
                width: parent.width
                visible: page.withPassword
                enabled: !page.busy
                //% "User name"
                label: qsTrId("cloudy-login-user")
                placeholderText: label
                inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                EnterKey.iconSource: "image://theme/icon-m-enter-next"
                EnterKey.onClicked: password.forceActiveFocus()
            }
            PasswordField {
                id: password
                visible: page.withPassword
                enabled: !page.busy
                //% "App password"
                label: qsTrId("cloudy-login-password")
                placeholderText: label
                EnterKey.iconSource: "image://theme/icon-m-enter-accept"
                EnterKey.onClicked: page.submit()
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                visible: text !== ""
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.errorColor
                text: accounts.loginError !== "" ? accounts.loginError
                    : accounts.isPlainHttp(address.text)
                      //% "Without https, others on the network can read your password and files."
                      ? qsTrId("cloudy-login-http") : ""
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                text: accounts.loginState === "browser"
                      //% "Log in in the browser and grant access, then come back to Cloudy."
                      ? qsTrId("cloudy-login-waiting")
                      : page.withPassword
                        //% "Create an app password on your Nextcloud: Settings → Security → Devices & sessions."
                        ? qsTrId("cloudy-login-password-hint")
                        //% "Your browser opens the login page of your Nextcloud. Cloudy never sees your password."
                        : qsTrId("cloudy-login-hint")
            }
            Column { // Sailfish's browser is too old for the login page of newer Nextclouds
                width: parent.width
                spacing: Theme.paddingMedium
                visible: accounts.loginState === "browser"
                Label {
                    x: Theme.horizontalPageMargin
                    width: parent.width - 2 * x
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.fontSizeSmall
                    color: Theme.secondaryColor
                    //% "Does the page stay empty? Sailfish's browser can't show the login of some newer Nextcloud versions. Use an app password, or open the link in another browser, for example on a computer, and leave Cloudy open."
                    text: qsTrId("cloudy-login-emptypage")
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    preferredWidth: Theme.buttonWidthLarge
                    text: qsTrId("cloudy-login-use-password")
                    onClicked: { accounts.cancelLogin(); page.withPassword = true }
                }
                Button {
                    anchors.horizontalCenter: parent.horizontalCenter
                    preferredWidth: Theme.buttonWidthLarge
                    text: qsTrId("cloudy-share-copy")
                    onClicked: {
                        Clipboard.text = page.link
                        Notices.show(qsTrId("cloudy-share-copied"), Notice.Short, Notice.Center)
                    }
                }
            }
            BusyIndicator {
                anchors.horizontalCenter: parent.horizontalCenter
                running: page.busy
                visible: running
            }
            Button {
                anchors.horizontalCenter: parent.horizontalCenter
                text: page.busy
                      //% "Cancel"
                      ? qsTrId("cloudy-cancel") : qsTrId("cloudy-login-title")
                enabled: page.busy || address.text.trim() !== ""
                onClicked: page.busy ? accounts.cancelLogin() : page.submit()
            }
        }
        VerticalScrollDecorator {}
    }
}
