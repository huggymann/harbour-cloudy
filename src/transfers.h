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

    int pause = 2000; // ms before the first new try, then twice as long each time

    // The copy on the phone, "" if there is none or the server has another version by now. It may
    // have been edited since.
    Q_INVOKABLE QString localFile(const QVariantMap &entry) const;
    Q_INVOKABLE void removeLocal(const QString &remote);
    Q_INVOKABLE QVariantList localFiles() const;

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
    void progressChanged();
    void downloaded(const QString &remote, const QString &local);
    void uploaded(const QString &remote);
    void conflict(const QString &remote);
    void failed(const QString &remote, const QString &error);
    // The file at `local` was edited or isn't Cloudy's; the download was saved as `saved`.
    void keptLocal(const QString &local, const QString &saved);

private:
    void load();
    void add(Transfer t);
    void save(const Transfer &t);
    void forget(int id);
    void beginWrite(); // before changing the database
    void commit();
    bool unchanged(const QString &local) const; // still as Cloudy saved it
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
    QNetworkReply *watch(int id, QNetworkReply *reply, std::function<void(QNetworkReply *)> done, int timeout = 60000);
    QString base() const;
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
