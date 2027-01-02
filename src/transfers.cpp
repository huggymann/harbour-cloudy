// SPDX-License-Identifier: GPL-3.0-only
#include "transfers.h"

#include <cstdio>
#include <utime.h>

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStandardPaths>
#include <QUuid>

#include "client.h"
#include "errorlog.h"
#include "http.h"
#include "network.h"
#include "settings.h"

namespace {

const int KeepDone = 100; // finished transfers in the list
const qint64 Chunk = 10 * 1024 * 1024; // the server takes 5 MB to 5 GB, at most 10000 of them

// A window of a file as the body of one chunk, so that nothing is held in memory.
class FilePart : public QIODevice
{
public:
    FilePart(const QString &path, qint64 offset, qint64 length)
        : m_file(path), m_offset(offset), m_length(length)
    {
        if (m_file.open(QIODevice::ReadOnly) && m_file.seek(offset))
            open(QIODevice::ReadOnly | QIODevice::Unbuffered);
    }
    qint64 size() const override { return m_length; }
    bool seek(qint64 pos) override { return QIODevice::seek(pos) && m_file.seek(m_offset + pos); }

protected:
    qint64 readData(char *data, qint64 max) override
    {
        const qint64 left = m_length - (m_file.pos() - m_offset);
        return left <= 0 ? -1 : m_file.read(data, qMin(max, left));
    }
    qint64 writeData(const char *, qint64) override { return -1; }

private:
    QFile m_file;
    qint64 m_offset;
    qint64 m_length;
};

QByteArray mtime(const QString &path)
{
    return QByteArray::number(QFileInfo(path).lastModified().toMSecsSinceEpoch() / 1000);
}

const QString DownloadFolder = QStringLiteral("transfers/downloads"); // in the settings

QString standardFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
}

// In even seconds: a memory card with FAT knows no others, and the file would look edited later.
void setTime(const QString &path, const QDateTime &modified)
{
    if (!modified.isValid())
        return;
    struct utimbuf times;
    times.actime = times.modtime = time_t(modified.toMSecsSinceEpoch() / 2000 * 2);
    utime(QFile::encodeName(path).constData(), &times);
}

bool sameContent(const QString &one, const QString &other)
{
    QFile a(one), b(other);
    if (!a.open(QIODevice::ReadOnly) || !b.open(QIODevice::ReadOnly) || a.size() != b.size())
        return false;
    while (!a.atEnd()) {
        const QByteArray data = a.read(1024 * 1024);
        if (data.isEmpty() || data != b.read(1024 * 1024))
            return false;
    }
    return true;
}

// The ETag of what was just uploaded.
QString newEtag(QNetworkReply *reply)
{
    const QByteArray etag = reply->rawHeader("OC-ETag");
    return QString::fromUtf8(etag.isEmpty() ? reply->rawHeader("ETag") : etag);
}

// The server is being updated. WebDAV says so in the answer's body, the rest in a header.
bool inMaintenance(QNetworkReply *reply)
{
    return Client::status(reply) == 503
        && (reply->hasRawHeader("X-Nextcloud-Maintenance-Mode") || reply->peek(4096).contains("ServerMaintenanceMode"));
}

bool run(QSqlQuery &q)
{
    if (q.exec())
        return true;
    qWarning("cloudy: database: %s", qPrintable(q.lastError().text()));
    return false;
}

} // namespace

Transfers::Transfers(Client *client, Settings *settings, Network *network, QObject *parent)
    : QAbstractListModel(parent)
    , m_client(client)
    , m_settings(settings)
    , m_network(network)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("transfers"));
    m_db.setDatabaseName(dir + QStringLiteral("/transfers.sqlite"));
    if (!m_db.open())
        qWarning("cloudy: database: %s", qPrintable(m_db.lastError().text()));
    QSqlQuery q(m_db);
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS transfers (id INTEGER PRIMARY KEY, account TEXT, "
                          "upload INTEGER, local TEXT, remote TEXT, size INTEGER, state TEXT, error TEXT, "
                          "etag TEXT, fileid TEXT, chunks TEXT, replace INTEGER)"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS files (account TEXT, remote TEXT, local TEXT, etag TEXT, "
                          "size INTEGER, mtime INTEGER DEFAULT 0, PRIMARY KEY (account, remote))"));
    if (!m_db.record(QStringLiteral("files")).contains(QStringLiteral("mtime"))) // before 0.4.0
        q.exec(QStringLiteral("ALTER TABLE files ADD COLUMN mtime INTEGER DEFAULT 0"));
    if (!m_db.record(QStringLiteral("transfers")).contains(QStringLiteral("sync"))) { // before 1.1.0
        q.exec(QStringLiteral("ALTER TABLE transfers ADD COLUMN mtime INTEGER DEFAULT 0"));
        q.exec(QStringLiteral("ALTER TABLE transfers ADD COLUMN expect TEXT DEFAULT ''"));
        q.exec(QStringLiteral("ALTER TABLE transfers ADD COLUMN sync INTEGER DEFAULT 0"));
    }

    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, &Transfers::next);
    connect(m_client, &Client::accountChanged, this, &Transfers::load);
    connect(m_client, &Client::reached, this, [this]() { // by a list, for example
        if (unreachable())
            wake();
    });
    const auto reconsider = [this]() {
        if (paused() && m_current)
            stop();
        wake();
    };
    connect(m_network, &Network::changed, this, reconsider);
    connect(m_settings, &Settings::wifiOnlyChanged, this, reconsider);
    if (auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance()))
        connect(app, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state == Qt::ApplicationActive)
                wake();
        });
}

Transfers::~Transfers()
{
    if (m_reply)
        m_reply->disconnect(this);
    commit();
}

int Transfers::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_items.size();
}

QVariant Transfers::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_items.size())
        return QVariant();
    const Transfer &t = m_items.at(index.row());
    switch (role) {
    case NameRole: return t.remote.mid(t.remote.lastIndexOf(QLatin1Char('/')) + 1);
    case UploadRole: return t.upload;
    case LocalRole: return t.local;
    case RemoteRole: return t.remote;
    case SizeRole: return t.size;
    case DoneRole: return t.done;
    case StateRole: return t.state;
    case ErrorRole: return t.error;
    default: return QVariant();
    }
}

QHash<int, QByteArray> Transfers::roleNames() const
{
    return {{NameRole, "name"}, {UploadRole, "isUpload"}, {LocalRole, "local"}, {RemoteRole, "remote"},
            {SizeRole, "size"}, {DoneRole, "done"}, {StateRole, "transferState"}, {ErrorRole, "error"}};
}

int Transfers::openCount() const
{
    int n = 0;
    for (const Transfer &t : m_items)
        n += t.state == QLatin1String("waiting") || t.state == QLatin1String("active");
    return n;
}

int Transfers::problemCount() const
{
    int n = 0;
    for (const Transfer &t : m_items)
        n += t.state == QLatin1String("conflict") || t.state == QLatin1String("failed");
    return n;
}

bool Transfers::paused() const
{
    return m_settings->wifiOnly() && m_network->mobile();
}

double Transfers::progress() const
{
    for (const Transfer &t : m_items) {
        if (t.id == m_current)
            return t.size > 0 ? double(t.done) / t.size : 0;
    }
    return 0;
}

// --- the stored queue

void Transfers::load()
{
    stop();
    m_attempts = m_waits = 0;
    beginResetModel();
    m_items.clear();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("DELETE FROM transfers WHERE account = ? AND state = 'done' AND id NOT IN (SELECT id FROM "
                             "transfers WHERE account = ? AND state = 'done' ORDER BY id DESC LIMIT ?)"));
    q.addBindValue(m_client->accountId());
    q.addBindValue(m_client->accountId());
    q.addBindValue(KeepDone);
    run(q);
    q.prepare(QStringLiteral("SELECT id, upload, local, remote, size, state, error, etag, fileid, chunks, replace, "
                             "mtime, sync, expect FROM transfers WHERE account = ? ORDER BY id"));
    q.addBindValue(m_client->accountId());
    run(q);
    while (q.next()) {
        Transfer t;
        t.id = q.value(0).toInt();
        t.upload = q.value(1).toBool();
        t.local = q.value(2).toString();
        t.remote = q.value(3).toString();
        t.size = q.value(4).toLongLong();
        t.state = q.value(5).toString();
        t.error = q.value(6).toString();
        t.etag = q.value(7).toString();
        t.fileId = q.value(8).toString();
        t.chunks = q.value(9).toString();
        t.replace = q.value(10).toBool();
        t.mtime = q.value(11).toLongLong();
        t.sync = q.value(12).toInt();
        t.expect = q.value(13).toString();
        if (t.state == QLatin1String("active"))
            t.state = QStringLiteral("waiting");
        m_items.append(t);
    }
    endResetModel();
    emit changed();
    emit localFilesChanged();
    next();
}

void Transfers::add(Transfer t)
{
    for (const Transfer &other : m_items) { // already on its way
        if (other.upload == t.upload && other.remote == t.remote && other.local == t.local
            && other.state != QLatin1String("done") && other.state != QLatin1String("failed"))
            return;
    }
    for (int i = m_items.size() - 1; t.sync && i >= 0; --i) { // tried again: the old failure is history
        if (m_items.at(i).sync == t.sync && m_items.at(i).remote == t.remote && m_items.at(i).state == QLatin1String("failed"))
            forget(m_items.at(i).id);
    }
    t.state = QStringLiteral("waiting");
    beginWrite();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("INSERT INTO transfers (account, upload, local, remote, size, state, error, etag, "
                             "fileid, chunks, replace, sync, expect) VALUES (?, ?, ?, ?, ?, ?, '', ?, ?, '', ?, ?, ?)"));
    for (const QVariant &v : {QVariant(m_client->accountId()), QVariant(t.upload), QVariant(t.local),
                              QVariant(t.remote), QVariant(t.size), QVariant(t.state), QVariant(t.etag),
                              QVariant(t.fileId), QVariant(t.replace), QVariant(t.sync), QVariant(t.expect)})
        q.addBindValue(v);
    if (!run(q))
        return;
    t.id = q.lastInsertId().toInt();
    beginInsertRows(QModelIndex(), m_items.size(), m_items.size());
    m_items.append(t);
    endInsertRows();
    emit changed();
    next();
}

// Everything changed until the event loop runs again is written in one go: each transaction waits
// for the storage, which takes seconds for a few hundred files one by one.
void Transfers::beginWrite()
{
    if (m_writing)
        return;
    m_writing = m_db.transaction();
    QTimer::singleShot(0, this, &Transfers::commit);
}

void Transfers::commit()
{
    if (m_writing && !m_db.commit())
        qWarning("cloudy: database: %s", qPrintable(m_db.lastError().text()));
    m_writing = false;
}

void Transfers::save(const Transfer &t)
{
    beginWrite();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("UPDATE transfers SET local = ?, remote = ?, size = ?, state = ?, error = ?, etag = ?, chunks = ?, "
                             "replace = ?, mtime = ? WHERE id = ?"));
    for (const QVariant &v : {QVariant(t.local), QVariant(t.remote), QVariant(t.size), QVariant(t.state), QVariant(t.error),
                              QVariant(t.etag), QVariant(t.chunks), QVariant(t.replace), QVariant(t.mtime), QVariant(t.id)})
        q.addBindValue(v);
    run(q);
}

void Transfers::forget(int id)
{
    const int row = rowOf(id);
    if (row < 0)
        return;
    beginWrite();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("DELETE FROM transfers WHERE id = ?"));
    q.addBindValue(id);
    run(q);
    beginRemoveRows(QModelIndex(), row, row);
    m_items.removeAt(row);
    endRemoveRows();
    emit changed();
}

int Transfers::rowOf(int id) const
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).id == id)
            return i;
    }
    return -1;
}

Transfer *Transfers::find(int id)
{
    const int row = rowOf(id);
    return row < 0 ? nullptr : &m_items[row];
}

void Transfers::touch(int id)
{
    const int row = rowOf(id);
    if (row >= 0)
        emit dataChanged(index(row), index(row));
}

// --- what the user does

bool Transfers::upload(const QUrl &file, const QString &folder)
{
    const QString path = file.isLocalFile() ? file.toLocalFile() : file.toString();
    const QFileInfo info(path);
    if (!info.isFile() || !info.isReadable())
        return false;
    Transfer t;
    t.upload = true;
    t.local = info.absoluteFilePath();
    t.remote = Dav::joinPath(folder, info.fileName());
    t.size = info.size();
    add(t);
    return true;
}

void Transfers::download(const QVariantMap &entry)
{
    const QString path = entry.value(QStringLiteral("path")).toString();
    if (entry.value(QStringLiteral("isDir")).toBool()) {
        QNetworkRequest r = m_client->request(m_client->davUrl(m_client->filesRoot() + path));
        r.setRawHeader("Depth", "1");
        m_client->send("PROPFIND", r, Dav::propfindBody(), this, [this, path](QNetworkReply *reply) {
            if (!Client::ok(reply)) {
                emit failed(path, Client::errorText(reply));
                return;
            }
            for (const FileEntry &e : Dav::parse(reply->readAll(), m_client->filesRoot())) {
                // Only what is really below this folder, or a wrong answer would loop forever.
                if (e.path.startsWith(path + QLatin1Char('/')) && !e.encrypted)
                    download(e.toMap());
            }
        });
        return;
    }
    if (!localFile(entry).isEmpty()) {
        emit downloaded(path, localFile(entry));
        return;
    }
    Transfer t;
    t.local = localPath(base(), path);
    t.remote = path;
    t.size = entry.value(QStringLiteral("size")).toLongLong();
    t.etag = entry.value(QStringLiteral("etag")).toString();
    t.fileId = entry.value(QStringLiteral("fileId")).toString();
    if (t.local.isEmpty()) {
        //% "This file name can't be used on the phone"
        emit failed(path, qtTrId("cloudy-transfer-name"));
        return;
    }
    add(t);
}

void Transfers::syncDownload(int sync, const FileEntry &e, const QString &local, const QString &expect)
{
    Transfer t;
    t.sync = sync;
    t.local = local;
    t.remote = e.path;
    t.size = e.size;
    t.etag = e.etag;
    t.fileId = e.fileId;
    t.expect = expect;
    add(t);
}

void Transfers::syncUpload(int sync, const QString &local, const QString &remote, const QString &etag)
{
    Transfer t;
    t.sync = sync;
    t.upload = true;
    t.local = local;
    t.remote = remote;
    t.size = QFileInfo(local).size();
    t.etag = etag;
    t.replace = !etag.isEmpty();
    add(t);
}

int Transfers::openOf(int sync) const
{
    int n = 0;
    for (const Transfer &t : m_items)
        n += t.sync == sync && (t.state == QLatin1String("waiting") || t.state == QLatin1String("active"));
    return n;
}

void Transfers::removeSync(int sync)
{
    for (int i = m_items.size() - 1; i >= 0; --i) {
        if (m_items.at(i).sync == sync)
            cancel(i);
    }
}

QString Transfers::stamp(const QString &local)
{
    const QFileInfo info(local);
    return info.isFile() ? QString::number(info.size()) + QLatin1Char(':') + QString::fromLatin1(mtime(local)) : QString();
}

void Transfers::cancel(int row)
{
    if (row < 0 || row >= m_items.size())
        return;
    const Transfer t = m_items.at(row);
    if (t.id == m_current)
        stop();
    m_attempts = 0;
    if (!t.upload && t.state != QLatin1String("done"))
        QFile::remove(partPath(t.local, t.etag));
    if (!t.chunks.isEmpty() && t.state != QLatin1String("done"))
        m_client->send("DELETE", m_client->request(m_client->davUrl(chunkRoot(t))), QByteArray(), this,
                       [](QNetworkReply *) {});
    forget(t.id);
    wake();
}

void Transfers::retry(int row)
{
    if (row < 0 || row >= m_items.size() || m_items.at(row).state != QLatin1String("failed"))
        return;
    Transfer &t = m_items[row];
    const QString local = t.upload || t.sync ? t.local : localPath(base(), t.remote);
    if (local != t.local) { // the user chose another folder since
        QFile::remove(partPath(t.local, t.etag));
        t.local = local;
    }
    t.state = QStringLiteral("waiting");
    t.error.clear();
    save(t);
    touch(t.id);
    wake();
}

void Transfers::resolve(int row, const QString &choice)
{
    if (row < 0 || row >= m_items.size() || m_items.at(row).state != QLatin1String("conflict"))
        return;
    Transfer &t = m_items[row];
    if (choice == QLatin1String("replace"))
        t.replace = true; // the version that is there now
    else
        // The time makes it free in practice; if not, it is a conflict again.
        t.remote = numbered(t.remote, QDateTime::currentDateTime().toString(QStringLiteral("hhmmss")).toInt());
    t.etag.clear();
    t.state = QStringLiteral("waiting");
    t.error.clear();
    save(t);
    touch(t.id);
    wake();
}

void Transfers::clearFinished()
{
    for (int i = m_items.size() - 1; i >= 0; --i) {
        if (m_items.at(i).state == QLatin1String("done"))
            forget(m_items.at(i).id);
    }
}

void Transfers::removeAccount(const QString &account)
{
    beginWrite();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT local, etag FROM transfers WHERE account = ? AND upload = 0 AND state != 'done'"));
    q.addBindValue(account);
    run(q);
    while (q.next())
        QFile::remove(partPath(q.value(0).toString(), q.value(1).toString()));
    q.prepare(QStringLiteral("DELETE FROM transfers WHERE account = ?"));
    q.addBindValue(account);
    run(q);
}

// --- the copies on the phone

QString Transfers::account() const
{
    QString account = m_client->user() + QLatin1Char('@') + QUrl(m_client->server()).host();
    return account.replace(QLatin1Char('/'), QLatin1Char('_'));
}

QString Transfers::base() const
{
    return downloadFolder() + QStringLiteral("/Cloudy/") + account();
}

QString Transfers::downloadFolder() const
{
    const QString chosen = m_settings->store().value(DownloadFolder).toString();
    return chosen.isEmpty() ? standardFolder() : chosen;
}

QString Transfers::setDownloadFolder(const QString &folder)
{
    const QString here = QDir::cleanPath(folder);
    if (here == downloadFolder())
        return QString();
    if ((QDir::homePath() + QLatin1Char('/')).startsWith(here + QLatin1Char('/')) || here.count(QLatin1Char('/')) < 3)
        return qtTrId("cloudy-sync-toohigh");
    if (syncsDownloadsOf && syncsDownloadsOf(here))
        return qtTrId("cloudy-sync-taken");
    const bool usual = here == standardFolder(); // created when it is needed
    if (!usual && (!QFileInfo(here).isDir() || !QFileInfo(here).isWritable()))
        return qtTrId("cloudy-sync-readonly");
    if (usual)
        m_settings->store().remove(DownloadFolder);
    else
        m_settings->store().setValue(DownloadFolder, here);
    emit downloadFolderChanged();
    return QString();
}

bool Transfers::downloadsMeet(const QString &folder, const QString &local)
{
    const QString ours = folder + QStringLiteral("/Cloudy/");
    // Beside the accounts' folders there is room for others: Documents/Cloudy/<name> is what
    // synchronised folders are offered.
    return ours.startsWith(local + QLatin1Char('/'))
        || (local.startsWith(ours) && local.mid(ours.size()).section(QLatin1Char('/'), 0, 0).contains(QLatin1Char('@')));
}

bool Transfers::folderMissing(const Transfer &t) const
{
    const QString rest = QStringLiteral("/Cloudy/") + account() + t.remote;
    if (t.sync || !t.local.endsWith(rest))
        return false;
    const QString folder = t.local.left(t.local.size() - rest.size());
    return folder != standardFolder() && !QFileInfo(folder).isDir();
}

QString Transfers::localPath(const QString &base, const QString &remote)
{
    const QStringList parts = remote.split(QLatin1Char('/'), QString::SkipEmptyParts);
    for (const QString &part : parts) {
        if (part == QLatin1String("..") || part == QLatin1String(".") || part.contains(QChar(0))
            || part.toUtf8().size() > 250)
            return QString();
    }
    return parts.isEmpty() ? QString() : base + QLatin1Char('/') + parts.join(QLatin1Char('/'));
}

QString Transfers::partPath(const QString &local, const QString &etag)
{
    const QByteArray key = (local + QLatin1Char('\n') + etag).toUtf8();
    return QFileInfo(local).path() + QStringLiteral("/.cloudy-")
        + QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha1).toHex()) + QStringLiteral(".part");
}

bool Transfers::unchanged(const QString &local) const
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT size, mtime FROM files WHERE account = ? AND local = ?"));
    q.addBindValue(m_client->accountId());
    q.addBindValue(local);
    const QFileInfo info(local);
    return run(q) && q.next() && info.isFile() && info.size() == q.value(0).toLongLong()
        && mtime(local).toLongLong() == q.value(1).toLongLong();
}

QString Transfers::olderCopy(const Transfer &t) const
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT local FROM files WHERE account = ? AND remote = ?"));
    q.addBindValue(m_client->accountId());
    q.addBindValue(t.remote);
    return run(q) && q.next() && unchanged(q.value(0).toString()) ? q.value(0).toString() : QString();
}

QString Transfers::freePath(const Transfer &t) const
{
    const QString older = olderCopy(t);
    if (!older.isEmpty() && QFileInfo(older).path() == QFileInfo(t.local).path())
        return older;
    QString path = t.local;
    for (int n = 2; QFileInfo::exists(path) || QFileInfo(path).isSymLink(); ++n)
        path = numbered(t.local, n);
    return path;
}

bool Transfers::isSynced(const QVariantMap &entry) const
{
    return syncedFile && !syncedFile(entry.value(QStringLiteral("path")).toString(),
                                     entry.value(QStringLiteral("etag")).toString()).isEmpty();
}

QString Transfers::localFile(const QVariantMap &entry) const
{
    if (isSynced(entry))
        return syncedFile(entry.value(QStringLiteral("path")).toString(), entry.value(QStringLiteral("etag")).toString());
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT local FROM files WHERE account = ? AND remote = ? AND etag = ?"));
    q.addBindValue(m_client->accountId());
    q.addBindValue(entry.value(QStringLiteral("path")));
    q.addBindValue(entry.value(QStringLiteral("etag")));
    if (!run(q) || !q.next())
        return QString();
    const QFileInfo info(q.value(0).toString());
    return info.isFile() ? info.filePath() : QString();
}

QVariantList Transfers::localFiles() const
{
    QVariantList list;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT remote, local FROM files WHERE account = ? ORDER BY remote"));
    q.addBindValue(m_client->accountId());
    run(q);
    while (q.next()) {
        const QFileInfo info(q.value(1).toString());
        if (info.isFile())
            list.append(QVariantMap{{QStringLiteral("path"), q.value(0)}, {QStringLiteral("local"), info.filePath()},
                                    {QStringLiteral("name"), info.fileName()}, {QStringLiteral("size"), info.size()},
                                    {QStringLiteral("modified"), info.lastModified()}});
    }
    return list;
}

void Transfers::removeLocal(const QString &remote)
{
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT local FROM files WHERE account = ? AND remote = ?"));
    q.addBindValue(m_client->accountId());
    q.addBindValue(remote);
    if (run(q) && q.next())
        QFile::remove(q.value(0).toString());
    beginWrite();
    q.prepare(QStringLiteral("DELETE FROM files WHERE account = ? AND remote = ?"));
    q.addBindValue(m_client->accountId());
    q.addBindValue(remote);
    run(q);
    emit localFilesChanged();
}

// --- running

void Transfers::next()
{
    if (m_current || !m_client->ready() || m_client->rejected() || paused() || m_retry.isActive())
        return;
    for (Transfer &t : m_items) {
        if (t.state != QLatin1String("waiting"))
            continue;
        t.state = QStringLiteral("active");
        t.done = 0;
        m_current = t.id;
        m_answered = false;
        touch(t.id);
        emit changed();
        if (t.upload)
            startUpload(&t);
        else
            startDownload(&t);
        return;
    }
}

void Transfers::wake()
{
    m_retry.stop();
    m_waits = 0;
    emit changed();
    next();
}

void Transfers::stop()
{
    m_retry.stop();
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
    if (Transfer *t = find(m_current)) {
        t->state = QStringLiteral("waiting");
        touch(t->id);
    }
    m_current = 0;
    emit changed();
}

void Transfers::finish(int id, const QString &state, const QString &error)
{
    Transfer *t = find(id);
    if (!t || id != m_current)
        return;
    t->state = state;
    t->error = error;
    save(*t);
    if (state == QLatin1String("failed"))
        ErrorLog::add(QStringLiteral("%1%2 failed at %3 of %4 bytes")
                          .arg(t->sync ? QStringLiteral("synchronising: ") : QString(),
                               t->upload ? QStringLiteral("upload") : QStringLiteral("download")).arg(t->done).arg(t->size));
    m_current = 0;
    m_attempts = 0;
    const Transfer copy = *t;
    touch(id);
    emit changed();
    if (copy.sync) {
        // What went well is on the folder's page, and a conflict is for the next comparison.
        if (state != QLatin1String("failed"))
            forget(id);
        if (state == QLatin1String("done"))
            emit synced(copy.sync, copy.remote, copy.etag, copy.size, copy.mtime);
        else
            emit syncFailed(copy.sync, copy.remote, error);
    } else if (state == QLatin1String("conflict"))
        emit conflict(copy.remote);
    else if (state == QLatin1String("failed"))
        emit failed(copy.remote, error);
    else if (copy.upload)
        emit uploaded(copy.remote);
    else
        emit downloaded(copy.remote, copy.local);
    if (!copy.upload && !copy.sync && state == QLatin1String("done"))
        emit localFilesChanged();
    if (copy.upload && state == QLatin1String("done"))
        emit m_client->folderChanged(Dav::parentPath(copy.remote));
    // Not from here: a listener may have changed the queue.
    QTimer::singleShot(0, this, &Transfers::next);
}

void Transfers::failReply(int id, QNetworkReply *reply)
{
    const int code = Client::status(reply);
    if (code == 401) { // everything else would fail as well; goes on after the next login
        stop();
        m_client->reject();
        return;
    }
    // Not reached at all, or down for an update: no fault of this file. That can take hours, and
    // everything else would fail as well.
    const bool untrusted = reply->error() == QNetworkReply::SslHandshakeFailedError;
    if ((code == 0 && !m_answered && !untrusted) || inMaintenance(reply)) {
        stop();
        m_retry.start(qMin(pause << qMin(++m_waits, 10), 5 * 60 * 1000));
        emit changed();
        return;
    }
    // The network went away in the middle, or the server is busy: wait and go on where it stopped.
    if ((code == 0 || (code >= 200 && code < 300) || code == 423 || code == 429 || code == 502 || code == 503 || code == 504)
        && m_attempts < 5) {
        const int attempt = ++m_attempts;
        stop();
        m_retry.start(pause << attempt);
        return;
    }
    finish(id, QStringLiteral("failed"), Client::errorText(reply));
}

QNetworkReply *Transfers::watch(int id, QNetworkReply *reply, std::function<void(QNetworkReply *)> done, int timeout)
{
    m_reply = reply;
    Http::setTimeout(reply, timeout);
    connect(reply, &QNetworkReply::finished, this, [this, id, reply, done]() {
        reply->deleteLater();
        if (id != m_current || reply != m_reply)
            return;
        m_reply = nullptr;
        if (Client::status(reply)) {
            m_answered = true;
            if (!inMaintenance(reply))
                m_waits = 0;
        }
        done(reply);
    });
    return reply;
}

void Transfers::startDownload(Transfer *t)
{
    const int id = t->id;
    if (folderMissing(*t)) { // not created: it would be where the memory card is missing
        //% "Folder for downloads is missing. Choose another in the settings"
        finish(id, QStringLiteral("failed"), qtTrId("cloudy-transfer-folder"));
        return;
    }
    QDir().mkpath(QFileInfo(t->local).path());
    auto *file = new QFile(partPath(t->local, t->etag));
    const qint64 have = file->size() < t->size ? file->size() : 0;
    if (!file->open(have ? QIODevice::Append : QIODevice::WriteOnly)) {
        delete file;
        //% "The file can't be saved on the phone"
        finish(id, QStringLiteral("failed"), qtTrId("cloudy-transfer-write"));
        return;
    }
    QNetworkRequest r = m_client->request(m_client->davUrl(m_client->filesRoot() + t->remote));
    r.setRawHeader("Accept-Encoding", "identity");
    // This version only: parts of two versions must never end up in one file.
    r.setRawHeader("If-Match", t->etag.toUtf8());
    if (have)
        r.setRawHeader("Range", "bytes=" + QByteArray::number(have) + '-');
    t->done = have;
    QNetworkReply *reply = Http::manager()->get(r);
    file->setParent(reply);
    reply->setReadBufferSize(1024 * 1024);
    const auto write = [this, id, reply, file, have]() {
        Transfer *t = find(id);
        const int code = Client::status(reply);
        if (!t || (code != 200 && code != 206))
            return true;
        if (code == 200 && have && t->done == have) { // the server ignored the range
            file->resize(0);
            t->done = 0;
        }
        const QByteArray data = reply->readAll();
        if (file->write(data) != data.size())
            return false;
        t->done += data.size();
        touch(id);
        emit progressChanged();
        return true;
    };
    connect(reply, &QNetworkReply::readyRead, this, [this, id, reply, write]() {
        if (reply == m_reply && !write()) {
            finish(id, QStringLiteral("failed"), qtTrId("cloudy-transfer-write"));
            reply->abort();
        }
    });
    watch(id, reply, [this, id, file, write, have](QNetworkReply *reply) {
        Transfer *t = find(id);
        const int code = Client::status(reply);
        if (code == 412 || code == 416) {
            file->remove();
            //% "Changed on the server. Refresh and try again"
            finish(id, QStringLiteral("failed"), qtTrId("cloudy-transfer-changed"));
            return;
        }
        if (!Client::ok(reply)) {
            write();
            file->flush();
            if (code == 206 && t->done > have) // it does get on
                m_attempts = 0;
            failReply(id, reply);
            return;
        }
        if (!write() || !file->flush() || file->size() != t->size) {
            file->remove();
            finish(id, QStringLiteral("failed"), qtTrId("cloudy-transfer-write"));
            return;
        }
        file->close();
        if (t->sync) {
            setTime(file->fileName(), reply->header(QNetworkRequest::LastModifiedHeader).toDateTime());
            const bool placed = putInPlace(t, file);
            finish(id, placed ? QStringLiteral("done") : QStringLiteral("failed"),
                   placed ? QString() : qtTrId("cloudy-transfer-write"));
            return;
        }
        const QString wanted = t->local;
        const QString older = olderCopy(*t);
        const QString target = freePath(*t);
        if (QFileInfo::exists(target))
            QFile::remove(target); // the older version, unchanged
        if (!file->rename(target)) { // never replaces anything
            finish(id, QStringLiteral("failed"), qtTrId("cloudy-transfer-write"));
            return;
        }
        if (!older.isEmpty() && older != target)
            QFile::remove(older); // it was in the folder for downloads of that time
        t->local = target;
        setTime(t->local, reply->header(QNetworkRequest::LastModifiedHeader).toDateTime());
        beginWrite();
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("INSERT OR REPLACE INTO files (account, remote, local, etag, size, mtime) "
                                 "VALUES (?, ?, ?, ?, ?, ?)"));
        for (const QVariant &v : {QVariant(m_client->accountId()), QVariant(t->remote), QVariant(t->local),
                                  QVariant(t->etag), QVariant(t->size), QVariant(mtime(t->local).toLongLong())})
            q.addBindValue(v);
        run(q);
        finish(id, QStringLiteral("done"));
        if (target != wanted && QFileInfo::exists(wanted))
            emit keptLocal(wanted, target);
    });
}

bool Transfers::putInPlace(Transfer *t, QFile *part)
{
    const QFileInfo there(t->local);
    if (there.isSymLink() || (there.exists() && !there.isFile()))
        return false;
    if (there.exists() && (t->expect.isEmpty() || stamp(t->local) != t->expect)) {
        if (sameContent(part->fileName(), t->local)) {
            part->remove();
        } else {
            const int dot = there.fileName().lastIndexOf(QLatin1Char('.'));
            const QString name = there.fileName();
            const int at = dot > 0 ? dot : name.size();
            const QString wanted = there.path() + QLatin1Char('/') + name.left(at) + QStringLiteral(" (phone)") + name.mid(at);
            QString kept = wanted;
            for (int n = 2; QFileInfo::exists(kept) || QFileInfo(kept).isSymLink(); ++n)
                kept = numbered(wanted, n);
            if (!QFile::rename(t->local, kept))
                return false;
            emit syncKept(t->sync, kept);
        }
    }
    // In one step, so that there is always one of the two versions.
    if (part->exists() && std::rename(QFile::encodeName(part->fileName()).constData(), QFile::encodeName(t->local).constData()))
        return false;
    t->size = QFileInfo(t->local).size();
    t->mtime = mtime(t->local).toLongLong();
    return true;
}

qint64 Transfers::chunkSize(qint64 size)
{
    if (size <= 2 * Chunk)
        return 0;
    return qMax(Chunk, size / 9000 + 1);
}

QString Transfers::chunkRoot(const Transfer &t) const
{
    return QStringLiteral("/remote.php/dav/uploads/") + m_client->user() + QLatin1Char('/') + t.chunks;
}

void Transfers::startUpload(Transfer *t)
{
    const int id = t->id;
    const QFileInfo info(t->local);
    if (!info.isFile() || !info.isReadable()) {
        //% "The file is no longer on the phone"
        finish(id, QStringLiteral("failed"), qtTrId("cloudy-transfer-gone"));
        return;
    }
    const qint64 modified = mtime(t->local).toLongLong();
    if (info.size() != t->size || modified != t->mtime) {
        if (info.size() != t->size || t->mtime) // changed since: chunks already sent are worthless
            t->chunks.clear();
        t->size = info.size();
        t->mtime = modified;
        save(*t);
    }
    // Is the name taken? Asked before sending anything, so that a conflict costs no data.
    lookUp(id, [this, id](const FileEntry *there) {
        Transfer *t = find(id);
        // The very same file, e.g. a photo uploaded before: nothing to do.
        if (there && !there->isDir && there->size == t->size
            && there->modified.toMSecsSinceEpoch() / 1000 == t->mtime) {
            t->etag = there->etag;
            finish(id, QStringLiteral("done"));
            return;
        }
        // Replaced is only the version that was there when the user said so and the upload began.
        if (there && (!t->replace || there->isDir || (!t->etag.isEmpty() && t->etag != there->etag))) {
            finish(id, QStringLiteral("conflict"));
            return;
        }
        const QString etag = there ? there->etag : QString();
        if (t->etag != etag) {
            t->etag = etag;
            save(*t);
        }
        if (chunkSize(t->size))
            listChunks(id);
        else
            putWhole(id);
    });
}

void Transfers::lookUp(int id, std::function<void(const FileEntry *)> done)
{
    QNetworkRequest r = m_client->request(m_client->davUrl(m_client->filesRoot() + find(id)->remote));
    r.setRawHeader("Depth", "0");
    watch(id, Http::manager()->sendCustomRequest(r, "PROPFIND"), [this, id, done](QNetworkReply *reply) {
        if (Client::status(reply) == 404) {
            done(nullptr);
            return;
        }
        if (!Client::ok(reply)) {
            failReply(id, reply);
            return;
        }
        const QList<FileEntry> there = Dav::parse(reply->readAll(), m_client->filesRoot());
        if (there.isEmpty()) // something is there, but what?
            finish(id, QStringLiteral("conflict"));
        else
            done(&there.first());
    });
}

void Transfers::putWhole(int id)
{
    Transfer *t = find(id);
    QNetworkRequest r = m_client->request(m_client->davUrl(m_client->filesRoot() + t->remote));
    r.setRawHeader("Content-Type", "application/octet-stream");
    r.setRawHeader("X-OC-Mtime", QByteArray::number(t->mtime));
    if (t->etag.isEmpty())
        r.setRawHeader("If-None-Match", "*");
    else
        r.setRawHeader("If-Match", t->etag.toUtf8());
    auto *file = new QFile(t->local);
    file->open(QIODevice::ReadOnly);
    QNetworkReply *reply = Http::manager()->put(r, file);
    file->setParent(reply);
    connect(reply, &QNetworkReply::uploadProgress, this, [this, id](qint64 sent, qint64) {
        if (Transfer *t = find(id)) {
            t->done = sent;
            touch(id);
            emit progressChanged();
        }
    });
    watch(id, reply, [this, id](QNetworkReply *reply) {
        if (Client::status(reply) == 412)
            finish(id, QStringLiteral("conflict"));
        else if (Client::ok(reply))
            finishUpload(id, reply);
        else
            failReply(id, reply);
    });
}

void Transfers::finishUpload(int id, QNetworkReply *reply)
{
    find(id)->etag = newEtag(reply);
    finish(id, QStringLiteral("done"));
}

// Which chunks does the server have from an earlier try? They are named 00001, 00002, …
void Transfers::listChunks(int id)
{
    Transfer *t = find(id);
    const QByteArray destination = m_client->davUrl(m_client->filesRoot() + t->remote).toEncoded();
    if (t->chunks.isEmpty()) {
        t->chunks = QStringLiteral("cloudy-") + QUuid::createUuid().toString().mid(1, 36);
        save(*t);
        QNetworkRequest r = m_client->request(m_client->davUrl(chunkRoot(*t)));
        r.setRawHeader("Destination", destination);
        watch(id, Http::manager()->sendCustomRequest(r, "MKCOL"), [this, id](QNetworkReply *reply) {
            if (Client::ok(reply)) {
                putChunk(id);
                return;
            }
            Transfer *t = find(id);
            t->chunks.clear();
            save(*t);
            failReply(id, reply);
        });
        return;
    }
    QNetworkRequest r = m_client->request(m_client->davUrl(chunkRoot(*t)));
    r.setRawHeader("Depth", "1");
    watch(id, Http::manager()->sendCustomRequest(r, "PROPFIND"), [this, id](QNetworkReply *reply) {
        Transfer *t = find(id);
        if (Client::status(reply) == 404) { // the server cleans up after a day
            t->chunks.clear();
            listChunks(id);
            return;
        }
        if (!Client::ok(reply)) {
            failReply(id, reply);
            return;
        }
        QHash<int, qint64> sizes;
        for (const FileEntry &e : Dav::parse(reply->readAll(), chunkRoot(*t)))
            sizes.insert(e.name.toInt(), e.size);
        const qint64 chunk = chunkSize(t->size);
        int n = 1;
        while (qint64(n) * chunk < t->size && sizes.value(n) == chunk)
            ++n;
        t->done = qint64(n - 1) * chunk;
        putChunk(id);
    });
}

void Transfers::putChunk(int id)
{
    Transfer *t = find(id);
    if (t->done >= t->size) {
        joinChunks(id);
        return;
    }
    const qint64 chunk = chunkSize(t->size);
    const qint64 offset = t->done;
    const qint64 length = qMin(chunk, t->size - offset);
    const QString name = QStringLiteral("%1").arg(offset / chunk + 1, 5, 10, QLatin1Char('0'));
    auto *part = new FilePart(t->local, offset, length);
    if (!part->isOpen() || QFileInfo(t->local).size() != t->size) {
        delete part;
        finish(id, QStringLiteral("failed"), qtTrId("cloudy-transfer-gone"));
        return;
    }
    QNetworkRequest r = m_client->request(m_client->davUrl(chunkRoot(*t) + QLatin1Char('/') + name));
    r.setRawHeader("Content-Type", "application/octet-stream");
    r.setRawHeader("Destination", m_client->davUrl(m_client->filesRoot() + t->remote).toEncoded());
    r.setRawHeader("OC-Total-Length", QByteArray::number(t->size));
    r.setHeader(QNetworkRequest::ContentLengthHeader, length);
    QNetworkReply *reply = Http::manager()->put(r, part);
    part->setParent(reply);
    connect(reply, &QNetworkReply::uploadProgress, this, [this, id, offset](qint64 sent, qint64) {
        if (Transfer *t = find(id)) {
            t->done = offset + sent;
            touch(id);
            emit progressChanged();
        }
    });
    watch(id, reply, [this, id, offset, length](QNetworkReply *reply) {
        if (!Client::ok(reply)) {
            failReply(id, reply);
            return;
        }
        m_attempts = 0;
        find(id)->done = offset + length;
        putChunk(id);
    });
}

void Transfers::joinChunks(int id)
{
    if (find(id)->etag.isEmpty()) {
        moveChunks(id); // Overwrite: F is enough
        return;
    }
    // Sending the chunks may have taken hours: is it still the version to replace?
    lookUp(id, [this, id](const FileEntry *there) {
        if (there && there->etag == find(id)->etag)
            moveChunks(id);
        else
            finish(id, QStringLiteral("conflict"));
    });
}

void Transfers::moveChunks(int id)
{
    Transfer *t = find(id);
    if (QFileInfo(t->local).size() != t->size || mtime(t->local).toLongLong() != t->mtime) { // a mix of two versions
        t->chunks.clear();
        //% "The file changed during its upload"
        finish(id, QStringLiteral("failed"), qtTrId("cloudy-transfer-changing"));
        return;
    }
    QNetworkRequest r = m_client->request(m_client->davUrl(chunkRoot(*t) + QStringLiteral("/.file")));
    r.setRawHeader("Destination", m_client->davUrl(m_client->filesRoot() + t->remote).toEncoded());
    r.setRawHeader("OC-Total-Length", QByteArray::number(t->size));
    r.setRawHeader("X-OC-Mtime", QByteArray::number(t->mtime));
    r.setRawHeader("Overwrite", t->etag.isEmpty() ? "F" : "T");
    // Putting a large file together takes the server a while.
    watch(id, Http::manager()->sendCustomRequest(r, "MOVE"), [this, id](QNetworkReply *reply) {
        if (Client::status(reply) == 412)
            finish(id, QStringLiteral("conflict"));
        else if (Client::ok(reply))
            finishUpload(id, reply);
        else
            failReply(id, reply);
    }, 15 * 60 * 1000);
}

QString Transfers::numbered(const QString &path, int n)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    const int dot = path.lastIndexOf(QLatin1Char('.'));
    const int at = dot > slash + 1 ? dot : path.size();
    return path.left(at) + QStringLiteral(" (%1)").arg(n) + path.mid(at);
}
