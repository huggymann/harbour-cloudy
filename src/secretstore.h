// SPDX-License-Identifier: GPL-3.0-only
// One app password per account in Sailfish Secrets: an owner-only collection,
// unlocked with the device lock. Never written anywhere else.
#ifndef CLOUDY_SECRETSTORE_H
#define CLOUDY_SECRETSTORE_H

#include <functional>

#include <QByteArray>
#include <QObject>

namespace Sailfish { namespace Secrets { class SecretManager; } }

class SecretStore : public QObject
{
    Q_OBJECT

public:
    explicit SecretStore(QObject *parent = nullptr);

    // Emits loaded(data, error): data empty if nothing is stored; error non-empty if Secrets
    // failed (then data is empty too).
    void load(const QString &name);
    // Replaces what is stored; emits saved(ok).
    void save(const QString &name, const QByteArray &data);
    // Deletes it; emits saved(ok).
    void clear(const QString &name);

signals:
    void loaded(const QString &name, const QByteArray &data, const QString &error);
    void saved(const QString &name, bool ok);

private:
    void ensureCollection(std::function<void(bool)> done);
    void remove(const QString &name, std::function<void(bool)> done);
    void write(const QString &name, const QByteArray &data, std::function<void(bool)> done);

    Sailfish::Secrets::SecretManager *m_manager;
};

#endif
