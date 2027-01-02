# SPDX-License-Identifier: GPL-3.0-only
# The logic shared by the app and the unit tests (tests/tests.pro).
INCLUDEPATH += $$PWD
HEADERS += $$PWD/http.h $$PWD/network.h $$PWD/settings.h $$PWD/davparser.h $$PWD/client.h \
    $$PWD/filemodel.h $$PWD/transfers.h $$PWD/autoupload.h \
    $$PWD/foldersync.h $$PWD/errorlog.h $$PWD/qrcode.h $$PWD/3rdparty/qrcodegen/qrcodegen.hpp
SOURCES += $$PWD/http.cpp $$PWD/network.cpp $$PWD/settings.cpp $$PWD/davparser.cpp \
    $$PWD/client.cpp $$PWD/filemodel.cpp $$PWD/transfers.cpp $$PWD/autoupload.cpp \
    $$PWD/foldersync.cpp $$PWD/errorlog.cpp $$PWD/qrcode.cpp $$PWD/3rdparty/qrcodegen/qrcodegen.cpp
