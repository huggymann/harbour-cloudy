// SPDX-License-Identifier: GPL-3.0-only
// Uploads new files of chosen folders while Cloudy runs (docs/decisions/0005): the camera's, and any
// others. Only what is new after it was switched on, unless the user asks for the older files too,
// and only to the account it was set up for. The system tells when something is saved there;
// Sailfish's own index of photos (Tracker) is closed to Store apps.
#ifndef CLOUDY_AUTOUPLOAD_H
#define CLOUDY_AUTOUPLOAD_H

#include <functional>

#include <QDateTime>
#include <QFileInfoList>
#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
#include <QVariantList>

class Client;
class Settings;
class Transfers;

class AutoUpload : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled NOTIFY changed) // for at least one folder
    // {id, source, target, dates, on, missing}. The first one is the camera: id and source "camera".
    // dates: "" all into the target folder, "year" into 2026, "month" into 2026/12
    Q_PROPERTY(QVariantList rules READ rules NOTIFY changed)
    Q_PROPERTY(int waiting READ waiting NOTIFY waitingChanged) // files found, but not in the queue yet
public:
    AutoUpload(Client *client, Settings *settings, Transfers *transfers, QObject *parent = nullptr);

    bool enabled() const;
    QVariantList rules() const;
    int waiting() const { return m_waiting; }
    // A further folder of the phone, switched off at first; "" if it has a rule already.
    Q_INVOKABLE QString add(const QString &source);
    Q_INVOKABLE void change(const QString &id, const QString &key, const QVariant &value); // target, dates, on
    Q_INVOKABLE void remove(const QString &id);
    // Files that were there before it was switched on: {count, size}
    Q_INVOKABLE QVariantMap older(const QString &id) const;
    Q_INVOKABLE void uploadOlder(const QString &id);

    void scan();

    int settle = 10000; // ms without a change until a file counts as completely written
    QString cards = QStringLiteral("/run/media"); // where memory cards are mounted

    // Files in `dirs` changed after `since` and before `until` (ms), oldest first.
    static QFileInfoList newFiles(const QStringList &dirs, qint64 since, qint64 until);
    static QString targetFor(const QString &target, const QString &dates, const QDateTime &taken);

signals:
    void changed();
    void waitingChanged();

private:
    QVariantMap rule(const QString &id) const;
    void store(const QVariantMap &rule); // also a new one
    void save(const QVariantList &rules);
    QStringList folders(const QVariantMap &rule) const;
    QStringList cameraFolders() const;
    void watch(const QStringList &dirs);
    void scanRule(int index);
    void upload(const QString &id, const QFileInfoList &files, const QString &cursor, int next);
    void count(); // what is waiting
    void makeFolders(QStringList folders, std::function<void(bool)> done);

    Client *m_client;
    Settings *m_settings;
    Transfers *m_transfers;
    QFileSystemWatcher m_watcher;
    QTimer m_later; // the next scan, when one is needed
    bool m_busy = false;
    int m_waiting = 0;
    bool m_more = false; // older files are left, when the queue is shorter
};

#endif
