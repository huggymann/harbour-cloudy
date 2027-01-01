// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0

Dialog {
    property alias note: field.text
    SilicaFlickable {
        anchors.fill: parent
        contentHeight: column.height
        Column {
            id: column
            width: parent.width
            DialogHeader {}
            TextArea {
                id: field
                width: parent.width
                focus: true
                label: qsTrId("cloudy-share-note")
                placeholderText: label
            }
        }
        VerticalScrollDecorator {}
    }
}
