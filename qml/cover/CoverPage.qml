// SPDX-License-Identifier: GPL-3.0-only
import QtQuick 2.6
import Sailfish.Silica 1.0

CoverBackground {
    CoverPlaceholder {
        text: cloud.ready ? cloud.displayName : "Cloudy"
        icon.source: "/usr/share/icons/hicolor/172x172/apps/harbour-cloudy.png"
    }
}
