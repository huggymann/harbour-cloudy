// SPDX-License-Identifier: GPL-3.0-only
// Uploads new photos and videos of the camera while Cloudy runs (docs/decisions/0005). Only what
// is taken after it was switched on, and only to the account it was switched on for. The system tells
// when the camera saves something; Sailfish's own index of photos (Tracker) is closed to Store apps.
#ifndef CLOUDY_AUTOUPLOAD_H
#define CLOUDY_AUTOUPLOAD_H

#include <QFileInfoList>
#include <QFileSystemWatcher>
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

    void scan();

    int settle = 10000; // ms without a change until a file counts as completely written
    QString cards = QStringLiteral("/run/media"); // where memory cards are mounted

    // Files in `dirs` changed after `since` and before `until` (ms), oldest first.
    static QFileInfoList newFiles(const QStringList &dirs, qint64 since, qint64 until);

signals:
    void enabledChanged();

private:
    QString key(const char *name) const;
    QStringList folders() const; // where the camera saves
    void watch(const QStringList &dirs);

    Client *m_client;
    Settings *m_settings;
    Transfers *m_transfers;
    QFileSystemWatcher m_watcher;
    QTimer m_later; // the next scan, when one is needed
    bool m_busy = false;
};

#endif
