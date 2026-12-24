// SPDX-License-Identifier: GPL-3.0-only
// Choose the album to add photos to.
import QtQuick 2.6
import Sailfish.Silica 1.0
import "../components"

Page {
    id: page

    signal picked(string album)

    AlbumsView { anchors.fill: parent; host: page; picking: true; onPicked: page.picked(album) }
}
