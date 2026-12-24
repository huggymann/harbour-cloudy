// SPDX-License-Identifier: GPL-3.0-only
// A folder, or one of the views across folders.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    property alias path: content.path
    property alias view: content.view
    property alias title: content.title

    FilesView { id: content; anchors.fill: parent; host: page }
}
