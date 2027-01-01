// SPDX-License-Identifier: GPL-3.0-only
#include "settings.h"

#include <QCryptographicHash>
#include <QStandardPaths>
#include <QUuid>

QString Settings::filePath()
{
    // Not AppConfigLocation: main() needs the language before the application has its names.
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/org.cloudy/harbour-cloudy/settings.ini");
}

Settings::Settings(QObject *parent)
    : QObject(parent)
    , m_settings(filePath(), QSettings::IniFormat)
{
}

static QByteArray pinHash(const QByteArray &salt, const QString &pin)
{
    QByteArray h = salt + pin.toUtf8();
    for (int i = 0; i < 100000; ++i)
        h = QCryptographicHash::hash(salt + h, QCryptographicHash::Sha256);
    return h.toHex();
}

void Settings::setPin(const QString &pin)
{
    if (pin.isEmpty()) {
        m_settings.remove(QStringLiteral("lock"));
    } else {
        const QByteArray salt = QUuid::createUuid().toRfc4122().toHex();
        m_settings.setValue(QStringLiteral("lock/salt"), salt);
        m_settings.setValue(QStringLiteral("lock/hash"), pinHash(salt, pin));
    }
    m_settings.sync();
    emit lockedChanged();
}

bool Settings::checkPin(const QString &pin) const
{
    return pinHash(m_settings.value(QStringLiteral("lock/salt")).toByteArray(), pin)
        == m_settings.value(QStringLiteral("lock/hash")).toByteArray();
}
