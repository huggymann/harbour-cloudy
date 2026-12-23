// SPDX-License-Identifier: GPL-3.0-only
// Uploads new photos and videos of the camera while Cloudy runs (docs/decisions/0005). Only what
// is taken after it was switched on, and only to the account it was switched on for.
#ifndef CLOUDY_AUTOUPLOAD_H
#define CLOUDY_AUTOUPLOAD_H

#include <QFileInfoList>
#include <QObject>
#include <QTimer>

class Client;
class Settings;
class Transfers;

class AutoUpload : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(QString folder READ folder CONSTANT)
public:
    AutoUpload(Client *client, Settings *settings, Transfers *transfers, QObject *parent = nullptr);

    bool enabled() const;
    void setEnabled(bool on);
    QString folder() const { return QStringLiteral("/InstantUpload"); } // as in the Android app

    Q_INVOKABLE void scan();

    // Files in `dirs` changed after `since` and before `until` (ms), oldest first.
    static QFileInfoList newFiles(const QStringList &dirs, qint64 since, qint64 until);

signals:
    void enabledChanged();

private:
    QString key(const char *name) const;

    Client *m_client;
    Settings *m_settings;
    Transfers *m_transfers;
    QTimer m_timer;
    bool m_busy = false;
};

#endif
