// SPDX-License-Identifier: GPL-3.0-only
// Stands in for src/secretstore.cpp in the tests: Sailfish Secrets has no daemon in the SDK image.
#include "fake_secretstore.h"

#include <QTimer>

QMap<QString, QByteArray> FakeSecrets::stored;

SecretStore::SecretStore(QObject *parent)
    : QObject(parent)
    , m_manager(nullptr)
{
    Q_UNUSED(m_manager)
}

void SecretStore::load(const QString &name)
{
    QTimer::singleShot(0, this, [this, name]() { emit loaded(name, FakeSecrets::stored.value(name), QString()); });
}

void SecretStore::save(const QString &name, const QByteArray &data)
{
    FakeSecrets::stored.insert(name, data);
    QTimer::singleShot(0, this, [this, name]() { emit saved(name, true); });
}

void SecretStore::clear(const QString &name)
{
    FakeSecrets::stored.remove(name);
    QTimer::singleShot(0, this, [this, name]() { emit saved(name, true); });
}
