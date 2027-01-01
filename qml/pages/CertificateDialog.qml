// SPDX-License-Identifier: GPL-3.0-only
// The server has a certificate that no authority vouches for. Only the user can know if it is right.
import QtQuick 2.6
import Sailfish.Silica 1.0

Dialog {
    id: dialog

    property var certificate // see Accounts
    // Four characters at a time are easier to compare.
    readonly property string fingerprint: certificate.fingerprint.match(/.{1,4}/g).join(" ")

    onAccepted: accounts.trust(certificate.server, certificate.fingerprint)

    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height + Theme.paddingLarge
        Column {
            id: column
            width: parent.width
            spacing: Theme.paddingLarge
            DialogHeader {
                //% "Trust"
                acceptText: qsTrId("cloudy-cert-trust")
                //% "Unknown certificate"
                title: qsTrId("cloudy-cert-title")
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                color: dialog.certificate.changed ? Theme.errorColor : Theme.highlightColor
                text: dialog.certificate.changed
                      //% "The server has another certificate than the one you trusted. If nobody renewed it, someone may be pretending to be your server."
                      ? qsTrId("cloudy-cert-changed")
                      //% "No known authority confirms that this is your server. That is normal for a certificate you made yourself. Otherwise someone may be pretending to be your server, and would get your password."
                      : qsTrId("cloudy-cert-unknown")
            }
            Column {
                width: parent.width
                DetailItem {
                    label: qsTrId("cloudy-login-server")
                    value: dialog.certificate.server
                }
                DetailItem {
                    //% "Issued for"
                    label: qsTrId("cloudy-cert-name")
                    value: dialog.certificate.name
                }
                DetailItem {
                    //% "Issued by"
                    label: qsTrId("cloudy-cert-issuer")
                    value: dialog.certificate.issuer
                }
                DetailItem {
                    //% "Valid until"
                    label: qsTrId("cloudy-cert-until")
                    value: Format.formatDate(dialog.certificate.until, Formatter.DateLong)
                }
            }
            SectionHeader {
                //% "Fingerprint (SHA-256)"
                text: qsTrId("cloudy-cert-fingerprint")
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.family: "monospace"
                font.pixelSize: Theme.fontSizeSmall
                text: dialog.fingerprint
            }
            Label {
                x: Theme.horizontalPageMargin
                width: parent.width - 2 * x
                wrapMode: Text.Wrap
                font.pixelSize: Theme.fontSizeSmall
                color: Theme.secondaryHighlightColor
                //% "Compare it with the one on the server. Cloudy then accepts exactly this certificate, for this server only."
                text: qsTrId("cloudy-cert-compare")
            }
        }
        VerticalScrollDecorator {}
    }
}
