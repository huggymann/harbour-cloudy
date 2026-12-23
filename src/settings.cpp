// SPDX-License-Identifier: GPL-3.0-only
#include "settings.h"

#include <QDir>

QString Settings::filePath()
{
    return QDir::homePath() + QStringLiteral("/.config/org.cloudy/harbour-cloudy/settings.ini");
}

Settings::Settings(QObject *parent)
    : QObject(parent)
    , m_settings(filePath(), QSettings::IniFormat)
{
}
