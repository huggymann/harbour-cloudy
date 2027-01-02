// SPDX-License-Identifier: GPL-3.0-only
// The error log, and the ways to pass it on.
import QtQuick 2.6
import Sailfish.Silica 1.0
import Sailfish.Share 1.0

Page {
    id: page

    readonly property string server: cloud.serverVersion

    function text() {
        return "Cloudy " + appVersion + "\n" + errorLog.phone + "\nNextcloud " + (server || "?") + "\n\n"
               + errorLog.entries.join("\n") + "\n"
    }
    function report() {
        Clipboard.text = text()
        // The ids of the fields in .github/ISSUE_TEMPLATE/bug_report.yml. The log is for the user to paste.
        var fields = { template: "bug_report.yml", version: appVersion, phone: errorLog.phone, server: server }
        Qt.openUrlExternally("https://github.com/huggymann/harbour-cloudy/issues/new?" + Object.keys(fields).map(function(key) {
            return key + "=" + encodeURIComponent(fields[key])
        }).join("&"))
        //% "Log copied. You can paste it into the form"
        Notices.show(qsTrId("cloudy-log-copied"), Notice.Long, Notice.Center)
    }

    ShareAction { id: share; mimeType: "text/plain" }

    SilicaListView {
        anchors.fill: parent
        model: errorLog.entries
        PullDownMenu {
            MenuItem {
                visible: errorLog.entries.length > 0
                //% "Empty the log"
                text: qsTrId("cloudy-log-clear")
                onClicked: errorLog.clear()
            }
            MenuItem {
                //% "Report a problem on GitHub"
                text: qsTrId("cloudy-log-report")
                onClicked: page.report()
            }
            MenuItem {
                //% "Copy"
                text: qsTrId("cloudy-log-copy")
                onClicked: Clipboard.text = page.text()
            }
            MenuItem {
                text: qsTrId("cloudy-details-send")
                onClicked: {
                    share.resources = [{ name: "cloudy-log.txt", data: page.text(), type: "text/plain" }]
                    share.trigger()
                }
            }
        }
        header: PageHeader {
            title: qsTrId("cloudy-log-title")
            descriptionWrapMode: Text.Wrap
            description: errorLog.phone + (page.server ? " · Nextcloud " + page.server : "")
        }
        delegate: Column {
            x: Theme.horizontalPageMargin
            width: parent.width - 2 * x
            bottomPadding: Theme.paddingMedium
            Label {
                text: modelData.substring(0, 19) // the date, see ErrorLog
                color: Theme.secondaryColor
                font.pixelSize: Theme.fontSizeExtraSmall
            }
            Label {
                width: parent.width
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                text: modelData.substring(20)
                font.pixelSize: Theme.fontSizeSmall
            }
        }
        ViewPlaceholder {
            enabled: errorLog.entries.length === 0
            //% "No errors"
            text: qsTrId("cloudy-log-empty")
            //% "You can still report a problem: pull down"
            hintText: qsTrId("cloudy-log-empty-hint")
        }
        VerticalScrollDecorator {}
    }
}
