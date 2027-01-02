// SPDX-License-Identifier: GPL-3.0-only
// The queue of uploads and downloads, one at a time, kept in SQLite so that it continues after a
// restart; and the record of which files are on the phone.
//  - Large uploads go in chunks (Nextcloud's chunked upload v2) and continue where they stopped.
//  - Downloads go into a .part file, continued with a Range request while the file on the server
//    is still the same (ETag).
//  - A file on the phone is replaced only if it is still exactly as Cloudy saved it. One that was
//    edited, or that isn't Cloudy's, stays; the server's version goes beside it under a new name.
//  - Nothing on the server is replaced unless the user said so: an upload whose name is taken
//    waits in the state "conflict".
//  - Files of synchronised folders (foldersync.h) use the same queue. They may replace the version
//    the folder was last in step with, and nothing else.
#ifndef CLOUDY_TRANSFERS_H
#define CLOUDY_TRANSFERS_H

#include <functional>

#include <QAbstractListModel>
#include <QPointer>
#include <QSqlDatabase>
#include <QTimer>
#include <QUrl>

#include "davparser.h"

class Client;
class Network;
class QFile;
class QNetworkReply;
class Settings;

struct Transfer
{
    int id = 0;
    bool upload = false;
    QString local;
    QString remote;
    qint64 size = 0;
    qint64 done = 0;
    QString state; // "waiting", "active", "conflict", "failed", "done"
    QString error;
    QString etag;   // download: the version being fetched; upload: the version to replace
    QString fileId; // download
    QString chunks; // upload: name of the chunk folder on the server
    bool replace = false;
    qint64 mtime = 0; // upload: seconds; of the file the chunks are from
    int sync = 0;     // the synchronised folder it belongs to
    QString expect;   // its download: the stamp() of the file it may replace
};

class Transfers : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(int openCount READ openCount NOTIFY changed) // not done, not failed
    Q_PROPERTY(int problemCount READ problemCount NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(bool paused READ paused NOTIFY changed) // waits for Wi-Fi
    Q_PROPERTY(bool unreachable READ unreachable NOTIFY changed) // tries again by itself
    Q_PROPERTY(double progress READ progress NOTIFY progressChanged) // of the current one
    Q_PROPERTY(QString downloadFolder READ downloadFolder NOTIFY downloadFolderChanged) // Downloads, or what the user chose
public:
    enum Role { NameRole = Qt::UserRole + 1, UploadRole, LocalRole, RemoteRole, SizeRole, DoneRole, StateRole, ErrorRole };

    Transfers(Client *client, Settings *settings, Network *network, QObject *parent = nullptr);
    ~Transfers() override;

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    int count() const { return m_items.size(); }
    int openCount() const;
    int problemCount() const;
    bool active() const { return m_current != 0; }
    bool paused() const;
    bool unreachable() const { return m_waits > 0; }
    double progress() const;

    Q_INVOKABLE bool upload(const QUrl &localFile, const QString &remoteFolder); // false: can't be read
    Q_INVOKABLE void download(const QVariantMap &entry); // a folder: everything in it
    Q_INVOKABLE void cancel(int row);
    Q_INVOKABLE void retry(int row);
    // choice: "replace" or "both" (uploads under a new name)
    Q_INVOKABLE void resolve(int row, const QString &choice);
    Q_INVOKABLE void clearFinished();
    // The account was logged out: forgets its queue and what was begun. Finished downloads stay.
    void removeAccount(const QString &account);

    // For synchronised folders. `expect` is the stamp of the file on the phone as it was after the
    // last time. Any other file there gets a new name, unless it has the same content. `etag` is the
    // version on the server to replace, "" if there should be none.
    void syncDownload(int sync, const FileEntry &entry, const QString &local, const QString &expect);
    void syncUpload(int sync, const QString &local, const QString &remote, const QString &etag);
    int openOf(int sync) const; // waiting or active
    void removeSync(int sync);
    static QString stamp(const QString &local); // size and time; "" if there is no such file
    // Where a synchronised folder has this version of a file, or "".
    std::function<QString(const QString &remote, const QString &etag)> syncedFile;
    // Would downloads into this folder of the phone end up in a synchronised one?
    std::function<bool(const QString &folder)> syncsDownloadsOf;
    void beginWrite(); // before changing the database

    int pause = 2000; // ms before the first new try, then twice as long each time

    // The copy on the phone, "" if there is none or the server has another version by now. It may
    // have been edited since.
    Q_INVOKABLE QString localFile(const QVariantMap &entry) const;
    Q_INVOKABLE bool isSynced(const QVariantMap &entry) const; // that copy is a synchronised folder's
    Q_INVOKABLE void removeLocal(const QString &remote);
    Q_INVOKABLE QVariantList localFiles() const;

    // Downloads go into <downloadFolder>/Cloudy/<user>@<server>. A new folder is for new downloads, what
    // is on the phone already stays. Returns why it can't be used, or "".
    QString downloadFolder() const;
    Q_INVOKABLE QString setDownloadFolder(const QString &folder);
    // Is `local` above or in the part of `folder` that downloads go to?
    static bool downloadsMeet(const QString &folder, const QString &local);

    // Where a file goes on the phone; empty if the path tries to leave `base`.
    static QString localPath(const QString &base, const QString &remote);
    static QString numbered(const QString &path, int n); // "/a/b.txt", 2 → "/a/b (2).txt"
    static qint64 chunkSize(qint64 fileSize); // 0: in one piece
    // Where a download is collected: a name of its own for each version, so that parts of two
    // versions never end up in one file.
    static QString partPath(const QString &local, const QString &etag);

signals:
    void changed();
    void localFilesChanged();
    void downloadFolderChanged();
    void progressChanged();
    void downloaded(const QString &remote, const QString &local);
    void uploaded(const QString &remote);
    void conflict(const QString &remote);
    void failed(const QString &remote, const QString &error);
    // The file at `local` was edited or isn't Cloudy's; the download was saved as `saved`.
    void keptLocal(const QString &local, const QString &saved);
    // Both sides have the same version now: the one with this ETag, size and time (in seconds).
    void synced(int sync, const QString &remote, const QString &etag, qint64 size, qint64 mtime);
    void syncFailed(int sync, const QString &remote, const QString &error); // "": it changed meanwhile
    void syncKept(int sync, const QString &copy); // the phone's own version, under its new name

private:
    void load();
    void add(Transfer t);
    void save(const Transfer &t);
    void forget(int id);
    void commit();
    bool putInPlace(Transfer *t, QFile *part); // a synchronised file; false: it can't be written
    bool unchanged(const QString &local) const; // still as Cloudy saved it
    QString olderCopy(const Transfer &t) const; // of a download, if it is unchanged; or ""
    QString freePath(const Transfer &t) const;  // where the finished download goes
    Transfer *find(int id);
    int rowOf(int id) const;
    void touch(int id); // the row changed
    void next();
    void wake(); // something changed for the better: try now, not when the pause is over
    void stop(); // the running request
    void finish(int id, const QString &state, const QString &error = QString());
    void failReply(int id, QNetworkReply *reply);

    void startDownload(Transfer *t);
    void startUpload(Transfer *t);
    // Asks for the entry at the upload's destination; null if there is none.
    void lookUp(int id, std::function<void(const FileEntry *)> done);
    void putWhole(int id);
    void listChunks(int id);
    void putChunk(int id);
    void joinChunks(int id);
    void moveChunks(int id);
    void finishUpload(int id, QNetworkReply *reply);
    QNetworkReply *watch(int id, QNetworkReply *reply, std::function<void(QNetworkReply *)> done, int timeout = 60000);
    QString account() const; // <user>@<server>
    QString base() const;
    bool folderMissing(const Transfer &t) const; // the one chosen for downloads, a memory card for example
    QString chunkRoot(const Transfer &t) const;

    Client *m_client;
    Settings *m_settings;
    Network *m_network;
    QSqlDatabase m_db;
    bool m_writing = false; // a transaction is open
    QList<Transfer> m_items;
    int m_current = 0;
    int m_attempts = 0; // of the current one that the server answered and that failed all the same
    int m_waits = 0;    // tries in a row that didn't reach the server
    bool m_answered = false; // the server answered something in this try
    QPointer<QNetworkReply> m_reply;
    QTimer m_retry;
};

#endif
