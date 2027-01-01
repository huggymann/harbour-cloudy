# SPDX-License-Identifier: GPL-3.0-only
TARGET = harbour-cloudy

VERSION = 1.1.0
DEFINES += APP_VERSION=\\\"$$VERSION\\\"

# id-based translations (qsTrId) like Jolla's apps; the base .ts holds the English (//% comments).
CONFIG += sailfishapp sailfishapp_i18n sailfishapp_i18n_idbased sailfishapp_i18n_unfinished c++14
QT += network sql
PKGCONFIG += sailfishsecrets

QMAKE_CXXFLAGS += -fstack-protector-strong -D_FORTIFY_SOURCE=2 -Wall -Wextra
QMAKE_LFLAGS += -Wl,-z,relro,-z,now

include(src/core.pri)
HEADERS += src/secretstore.h src/accounts.h
SOURCES += src/secretstore.cpp src/accounts.cpp src/main.cpp

DISTFILES += qml/*.qml qml/cover/*.qml qml/pages/*.qml qml/components/* \
    rpm/harbour-cloudy.spec harbour-cloudy.desktop

SAILFISHAPP_ICONS = 86x86 108x108 128x128 172x172

licenses.files = LICENSE
licenses.path = /usr/share/$${TARGET}/licenses
qrcodegen.files = src/3rdparty/qrcodegen/LICENSE
qrcodegen.path = /usr/share/$${TARGET}/licenses/qrcodegen
INSTALLS += licenses qrcodegen

TRANSLATIONS += translations/harbour-cloudy.ts translations/harbour-cloudy-de.ts
