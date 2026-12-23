# SPDX-License-Identifier: GPL-3.0-only
# Unit tests of the C++ core (scripts/test.sh runs them in the SDK image).
TEMPLATE = app
TARGET = tst_cloudy
CONFIG += c++14 testcase console
CONFIG -= app_bundle
QT += testlib network qml sql gui
DEFINES += APP_VERSION=\\\"test\\\"
include(../src/core.pri)
SOURCES += tst_cloudy.cpp
HEADERS += tst_server.h
