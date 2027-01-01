// SPDX-License-Identifier: GPL-3.0-only
// Folders that are kept on the phone: from the server only, or in both directions, while Cloudy
// is open (docs/decisions/0008). Compares server, phone and the state both had after the last time;
// the transfer queue does the copying.
//  - Changed on both sides: both versions stay, the phone's under a new name.
//  - Deleted on one side: nothing is deleted on the other until the user says so.
//  - A list that could not be read completely changes nothing.
#ifndef CLOUDY_FOLDERSYNC_H
#define CLOUDY_FOLDERSYNC_H

#include <QMap>
#include <QObject>
#include <QSet>
#include <QSqlDatabase>
#include <QTimer>
#include <QVariantList>

#include "davparser.h"

class Client;
class Transfers;

struct SyncFile
{
    QString etag; // the server's; empty for a file on the phone
    qint64 size = 0;
    qint64 mtime = 0; // seconds
};
using SyncFiles = QMap<QString, SyncFile>; // by path below the folder, "a/b.txt"

struct SyncPlan
{
    SyncFiles adopt;       // the same on both sides: only to be written down
    QStringList forget;    // gone from both sides, or a new beginning
    QStringList down, up;  // to copy
    QStringList goneThere; // deleted on the server, unchanged on the phone
    QStringList goneHere;  // deleted on the phone, unchanged on the server
    int problems = 0;      // a file here, a folder of the same name there
    bool later = false;    // something is still being written

    // `both`: also from the phone to the server. `settled`: files changed after this are left alone.
    static SyncPlan make(const SyncFiles &before, const SyncFiles &server, const SyncFiles &phone, bool both, qint64 settled);
};

class FolderSync : public QObject
{
    Q_OBJECT
    // {id, remote, local, both, busy, error, last, gone, kept}; `gone`: deletions to decide on
    Q_PROPERTY(QVariantList folders READ folders NOTIFY changed)
public:
    FolderSync(Client *client, Transfers *transfers, QObject *parent = nullptr);

    QVariantList folders() const;
    // Returns why not, or "".
    Q_INVOKABLE QString add(const QString &remote, const QString &local, bool both);
    Q_INVOKABLE void setBoth(int id, bool both);
    Q_INVOKABLE void remove(int id); // all files stay
    Q_INVOKABLE void sync(int id = 0); // 0: all
    Q_INVOKABLE QString suggested(const QString &remote) const; // a folder on the phone
    Q_INVOKABLE QVariantList deletions(int id) const; // [{path, here}]; here: was deleted on the phone
    // Delete on the other side as well, or else bring them back.
    Q_INVOKABLE void decide(int id, bool erase);
    void removeAccount(const QString &account);

    static SyncFiles filesOn(const QString &root, QStringList *links = nullptr);

    int settle = 10000; // ms without a change until a file counts as completely written

signals:
    void changed();

private:
    struct Folder
    {
        int id = 0;
        QString remote, local;
        bool both = false;
        qint64 last = 0;
        QString error;
        int kept = 0;
        QStringList goneThere, goneHere;
    };
    Folder *find(int id);
    void load();
    void startNext();
    void walk();
    void listed(const QString &folder, const QList<FileEntry> &entries);
    void compare();
    void feed();
    void check(); // are the transfers done?
    void finish(const QString &error = QString());
    void eraseThere(int id, const QStringList &paths);
    void forget(int id, const QString &path);
    void store(int id, const QString &path, const SyncFile &file);
    QString remotePath(const Folder &f, const QString &path) const;
    QString fileHere(const QString &remote, const QString &etag) const;

    Client *m_client;
    Transfers *m_transfers;
    QSqlDatabase m_db;
    QList<Folder> m_folders;
    QList<int> m_queue;
    QSet<int> m_erasing; // folders whose files are being deleted on the server, which leads to a run
    QTimer m_regular, m_soon, m_check;

    // The folder being worked on.
    int m_id = 0;
    int m_round = 0;
    int m_copied = 0, m_failed = 0;
    QString m_failure;
    bool m_waiting = false;     // for the transfers
    bool m_making = false;      // a folder on the server
    SyncFiles m_before, m_server;
    QMap<QString, QString> m_known;   // folder → ETag when everything below was in step
    QMap<QString, QString> m_etags;   // the same, as of now
    QMap<QString, FileEntry> m_entries;
    QStringList m_todo;         // folders still to be listed
    QStringList m_down, m_up;
    QSet<QString> m_made;       // folders that are on the server
    bool m_skipped = false;     // names the phone can't have, encrypted folders
};

#endif
