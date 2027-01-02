// SPDX-License-Identifier: GPL-3.0-only
#include "foldersync.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QNetworkReply>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>

#include "client.h"
#include "transfers.h"

namespace {

const int AtOnce = 20; // transfers in the queue

bool run(QSqlQuery &q)
{
    if (q.exec())
        return true;
    qWarning("cloudy: database: %s", qPrintable(q.lastError().text()));
    return false;
}

bool sameOrBelow(const QString &path, const QString &folder)
{
    return path == folder || path.startsWith(folder.endsWith(QLatin1Char('/')) ? folder : folder + QLatin1Char('/'));
}

// Is `path` itself, or a folder it is in, a file in `files`? Or is it a folder there?
bool clashes(const QString &path, const SyncFiles &files)
{
    for (int i = path.indexOf(QLatin1Char('/')); i > 0; i = path.indexOf(QLatin1Char('/'), i + 1)) {
        if (files.contains(path.left(i)))
            return true;
    }
    const auto next = files.lowerBound(path + QLatin1Char('/'));
    return next != files.end() && next.key().startsWith(path + QLatin1Char('/'));
}

} // namespace

// --- comparing

SyncPlan SyncPlan::make(const SyncFiles &before, const SyncFiles &server, const SyncFiles &phone, bool both, qint64 settled)
{
    SyncPlan plan;
    QSet<QString> paths = before.keys().toSet();
    paths += server.keys().toSet();
    paths += phone.keys().toSet();
    QStringList sorted = paths.toList();
    sorted.sort();
    for (const QString &path : sorted) {
        const bool known = before.contains(path), there = server.contains(path), here = phone.contains(path);
        const SyncFile b = before.value(path), s = server.value(path), p = phone.value(path);
        const bool sameHere = known && here && p.size == b.size && p.mtime == b.mtime;
        const bool sameThere = known && there && s.etag == b.etag;
        if (there && here && !sameThere && s.size == p.size && s.mtime == p.mtime) {
            plan.adopt.insert(path, SyncFile{s.etag, p.size, p.mtime}); // like uploads: size and time say so
            continue;
        }
        const bool writing = here && !sameHere && p.mtime > settled;
        if (there && here) {
            if (!sameThere) {
                if (writing)
                    plan.later = true;
                else
                    plan.down << path; // a file changed here as well gets a new name then
            } else if (!sameHere && both) {
                if (writing)
                    plan.later = true;
                else
                    plan.up << path;
            }
        } else if (there) {
            if (clashes(path, phone))
                ++plan.problems;
            else if (!known || !sameThere)
                plan.down << path;
            else if (both) // from the server only: deleted here to save space, and that's fine
                plan.goneHere << path;
        } else if (here) {
            if (sameHere)
                plan.goneThere << path;
            else if (!both) {
                if (known)
                    plan.forget << path;
            } else if (writing)
                plan.later = true;
            else if (clashes(path, server))
                ++plan.problems;
            else
                plan.up << path;
        } else {
            plan.forget << path;
        }
    }
    return plan;
}

SyncFiles FolderSync::filesOn(const QString &root, QStringList *links)
{
    SyncFiles files;
    QStringList todo{QString()};
    while (!todo.isEmpty()) {
        const QString folder = todo.takeLast();
        // Without hidden files: among them are Cloudy's unfinished downloads.
        for (const QFileInfo &f : QDir(root + QLatin1Char('/') + folder).entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (f.isSymLink()) { // may lead anywhere
                if (links)
                    *links << folder + f.fileName();
            } else if (f.isDir()) {
                todo << folder + f.fileName() + QLatin1Char('/');
            } else {
                files.insert(folder + f.fileName(), SyncFile{QString(), f.size(), f.lastModified().toMSecsSinceEpoch() / 1000});
            }
        }
    }
    return files;
}

// --- the list of folders

FolderSync::FolderSync(Client *client, Transfers *transfers, QObject *parent)
    : QObject(parent)
    , m_client(client)
    , m_transfers(transfers)
    , m_db(QSqlDatabase::database(QStringLiteral("transfers")))
{
    QSqlQuery q(m_db);
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS sync_folders (id INTEGER PRIMARY KEY AUTOINCREMENT, account TEXT, "
                          "remote TEXT, local TEXT, both INTEGER, last INTEGER DEFAULT 0)"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS sync_files (folder INTEGER, path TEXT, etag TEXT, size INTEGER, "
                          "mtime INTEGER, PRIMARY KEY (folder, path))"));
    q.exec(QStringLiteral("CREATE TABLE IF NOT EXISTS sync_dirs (folder INTEGER, path TEXT, etag TEXT, "
                          "PRIMARY KEY (folder, path))"));
    m_regular.setInterval(10 * 60 * 1000);
    m_soon.setSingleShot(true);
    m_check.setSingleShot(true);
    connect(&m_regular, &QTimer::timeout, this, [this]() { sync(); });
    connect(&m_soon, &QTimer::timeout, this, [this]() { sync(); });
    connect(&m_check, &QTimer::timeout, this, &FolderSync::check);
    m_regular.start();

    m_transfers->syncedFile = [this](const QString &remote, const QString &etag) { return fileHere(remote, etag); };
    m_transfers->syncsDownloadsOf = [this](const QString &folder) {
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("SELECT local FROM sync_folders")); // of all accounts
        run(q);
        while (q.next()) {
            if (Transfers::downloadsMeet(folder, q.value(0).toString()))
                return true;
        }
        return false;
    };
    connect(m_transfers, &Transfers::synced, this, [this](int id, const QString &remote, const QString &etag, qint64 size, qint64 mtime) {
        if (const Folder *f = find(id)) {
            store(id, remote.mid(f->remote.size() + (f->remote == QLatin1String("/") ? 0 : 1)), SyncFile{etag, size, mtime});
            m_copied += id == m_id;
            m_check.start(0);
        }
    });
    connect(m_transfers, &Transfers::syncFailed, this, [this](int id, const QString &, const QString &error) {
        if (id != m_id)
            return;
        if (error.isEmpty()) { // it changed meanwhile: compare again
            ++m_copied;
        } else {
            ++m_failed;
            m_failure = error;
        }
        m_check.start(0);
    });
    connect(m_transfers, &Transfers::syncKept, this, [this](int id, const QString &) {
        if (Folder *f = find(id))
            ++f->kept;
    });
    connect(m_transfers, &Transfers::changed, this, [this]() {
        if (m_waiting && !m_check.isActive())
            m_check.start(50);
    });
    connect(m_client, &Client::accountChanged, this, &FolderSync::load);
    connect(m_client, &Client::folderChanged, this, [this](const QString &path) { // by the user, in Cloudy
        for (const Folder &f : m_folders) {
            if (f.id != m_id && sameOrBelow(path, f.remote) && !m_soon.isActive())
                m_soon.start(5000);
        }
    });
    if (auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance()))
        connect(app, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
            if (state != Qt::ApplicationActive || m_soon.isActive())
                return;
            for (const Folder &f : m_folders) {
                if (QDateTime::currentMSecsSinceEpoch() - f.last > 60000) {
                    m_soon.start(1000);
                    return;
                }
            }
        });
}

void FolderSync::load()
{
    m_id = 0;
    m_waiting = m_making = false;
    m_queue.clear();
    m_erasing.clear(); // their answers are for the account before
    m_folders.clear();
    m_check.stop();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT id, remote, local, both, last FROM sync_folders WHERE account = ? ORDER BY remote"));
    q.addBindValue(m_client->accountId());
    run(q);
    while (q.next()) {
        Folder f;
        f.id = q.value(0).toInt();
        f.remote = q.value(1).toString();
        f.local = q.value(2).toString();
        f.both = q.value(3).toBool();
        f.last = q.value(4).toLongLong();
        m_folders << f;
    }
    emit changed();
    if (!m_folders.isEmpty())
        m_soon.start(3000);
}

FolderSync::Folder *FolderSync::find(int id)
{
    for (Folder &f : m_folders) {
        if (f.id == id)
            return &f;
    }
    return nullptr;
}

QVariantList FolderSync::folders() const
{
    QVariantList list;
    for (const Folder &f : m_folders)
        list << QVariantMap{{QStringLiteral("id"), f.id}, {QStringLiteral("remote"), f.remote}, {QStringLiteral("local"), f.local},
                            {QStringLiteral("both"), f.both}, {QStringLiteral("busy"), f.id == m_id || m_queue.contains(f.id) || m_erasing.contains(f.id)},
                            {QStringLiteral("error"), f.error},
                            {QStringLiteral("last"), f.last ? QVariant(QDateTime::fromMSecsSinceEpoch(f.last)) : QVariant()},
                            {QStringLiteral("gone"), f.goneHere.size() + f.goneThere.size()}, {QStringLiteral("kept"), f.kept}};
    return list;
}

QString FolderSync::suggested(const QString &remote) const
{
    const QString name = remote == QLatin1String("/") ? QStringLiteral("Nextcloud") : remote.mid(remote.lastIndexOf(QLatin1Char('/')) + 1);
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QStringLiteral("/Cloudy/") + name;
}

QString FolderSync::add(const QString &remote, const QString &local, bool both)
{
    const QString here = QDir::cleanPath(local);
    const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + QStringLiteral("/Cloudy");
    //% "Choose a folder inside one of the phone's folders, such as Documents"
    const QString tooHigh = qtTrId("cloudy-sync-toohigh");
    if (!m_client->ready() || sameOrBelow(QDir::homePath(), here) || here.count(QLatin1Char('/')) < 3)
        return tooHigh;
    //% "This folder, or one inside or above it, is already synchronised or used by Cloudy"
    const QString taken = qtTrId("cloudy-sync-taken");
    if (sameOrBelow(here, downloads) || sameOrBelow(downloads, here)
        || Transfers::downloadsMeet(m_transfers->downloadFolder(), here))
        return taken;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT account, remote, local FROM sync_folders"));
    run(q);
    while (q.next()) {
        const QString other = q.value(2).toString();
        if (sameOrBelow(here, other) || sameOrBelow(other, here))
            return taken;
        const QString otherRemote = q.value(1).toString();
        if (q.value(0).toString() == m_client->accountId()
            && (sameOrBelow(remote, otherRemote) || sameOrBelow(otherRemote, remote)))
            return taken;
    }
    if (!QDir().mkpath(here) || !QFileInfo(here).isWritable()) {
        //% "Cloudy can't write to this folder"
        return qtTrId("cloudy-sync-readonly");
    }
    q.prepare(QStringLiteral("INSERT INTO sync_folders (account, remote, local, both) VALUES (?, ?, ?, ?)"));
    for (const QVariant &v : {QVariant(m_client->accountId()), QVariant(remote), QVariant(here), QVariant(both)})
        q.addBindValue(v);
    if (!run(q))
        return q.lastError().text();
    Folder f;
    f.id = q.lastInsertId().toInt();
    f.remote = remote;
    f.local = here;
    f.both = both;
    m_folders << f;
    sync(f.id);
    return QString();
}

void FolderSync::setBoth(int id, bool both)
{
    Folder *f = find(id);
    if (!f || f->both == both)
        return;
    f->both = both;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("UPDATE sync_folders SET both = ? WHERE id = ?"));
    q.addBindValue(both);
    q.addBindValue(id);
    run(q);
    f->goneHere.clear();
    f->goneThere.clear();
    if (!both) { // what is waiting may be an upload
        if (id == m_id)
            finish();
        m_transfers->removeSync(id);
    }
    sync(id);
}

void FolderSync::remove(int id)
{
    if (!find(id))
        return;
    m_queue.removeAll(id);
    m_erasing.remove(id);
    for (int i = m_folders.size() - 1; i >= 0; --i) {
        if (m_folders.at(i).id == id)
            m_folders.removeAt(i);
    }
    if (id == m_id)
        finish();
    m_transfers->removeSync(id);
    for (const char *sql : {"DELETE FROM sync_files WHERE folder = ?", "DELETE FROM sync_dirs WHERE folder = ?",
                            "DELETE FROM sync_folders WHERE id = ?"}) {
        QSqlQuery q(m_db);
        q.prepare(QString::fromLatin1(sql));
        q.addBindValue(id);
        run(q);
    }
    emit changed();
}

void FolderSync::removeAccount(const QString &account)
{
    for (const char *sql : {"DELETE FROM sync_files WHERE folder IN (SELECT id FROM sync_folders WHERE account = ?)",
                            "DELETE FROM sync_dirs WHERE folder IN (SELECT id FROM sync_folders WHERE account = ?)",
                            "DELETE FROM sync_folders WHERE account = ?"}) {
        QSqlQuery q(m_db);
        q.prepare(QString::fromLatin1(sql));
        q.addBindValue(account);
        run(q);
    }
}

QString FolderSync::remotePath(const Folder &f, const QString &path) const
{
    return Dav::joinPath(f.remote, path);
}

QString FolderSync::fileHere(const QString &remote, const QString &etag) const
{
    for (const Folder &f : m_folders) {
        if (!sameOrBelow(remote, f.remote) || remote == f.remote)
            continue;
        const QString path = remote.mid(f.remote == QLatin1String("/") ? 1 : f.remote.size() + 1);
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("SELECT 1 FROM sync_files WHERE folder = ? AND path = ? AND etag = ?"));
        q.addBindValue(f.id);
        q.addBindValue(path);
        q.addBindValue(etag);
        const QString local = f.local + QLatin1Char('/') + path;
        if (run(q) && q.next() && QFileInfo(local).isFile())
            return local;
    }
    return QString();
}

void FolderSync::store(int id, const QString &path, const SyncFile &file)
{
    m_transfers->beginWrite();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO sync_files (folder, path, etag, size, mtime) VALUES (?, ?, ?, ?, ?)"));
    for (const QVariant &v : {QVariant(id), QVariant(path), QVariant(file.etag), QVariant(file.size), QVariant(file.mtime)})
        q.addBindValue(v);
    run(q);
}

void FolderSync::forget(int id, const QString &path)
{
    m_transfers->beginWrite();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("DELETE FROM sync_files WHERE folder = ? AND path = ?"));
    q.addBindValue(id);
    q.addBindValue(path);
    run(q);
    // An unchanged folder's files are taken from sync_files: no longer complete, so it's listed again.
    q.prepare(QStringLiteral("DELETE FROM sync_dirs WHERE folder = ?"));
    q.addBindValue(id);
    run(q);
}

// --- running, one folder after the other

void FolderSync::sync(int id)
{
    for (const Folder &f : m_folders) {
        if ((!id || f.id == id) && f.id != m_id && !m_queue.contains(f.id) && !m_erasing.contains(f.id))
            m_queue << f.id;
    }
    startNext();
    emit changed();
}

void FolderSync::startNext()
{
    if (m_id || m_queue.isEmpty())
        return;
    if (!m_client->ready() || m_client->rejected() || m_transfers->paused()) { // again with the next timer
        m_queue.clear();
        return;
    }
    m_id = m_queue.takeFirst();
    m_round = 0;
    m_copied = m_failed = 0;
    m_failure.clear();
    Folder *f = find(m_id);
    f->error.clear();
    if (m_transfers->openOf(m_id)) { // from the last time
        m_waiting = true;
        return;
    }
    m_todo = QStringList{QString()};
    walk();
}

// The server's list, one folder per request. A folder whose ETag is the same as when everything in
// it was in step has not changed, nor has anything below.
void FolderSync::walk()
{
    Folder *f = find(m_id);
    if (m_todo == QStringList{QString()}) { // the beginning
        m_before.clear();
        m_server.clear();
        m_known.clear();
        m_etags.clear();
        m_entries.clear();
        m_made.clear();
        m_skipped = false;
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("SELECT path, etag, size, mtime FROM sync_files WHERE folder = ?"));
        q.addBindValue(m_id);
        run(q);
        while (q.next())
            m_before.insert(q.value(0).toString(), SyncFile{q.value(1).toString(), q.value(2).toLongLong(), q.value(3).toLongLong()});
        q.prepare(QStringLiteral("SELECT path, etag FROM sync_dirs WHERE folder = ?"));
        q.addBindValue(m_id);
        run(q);
        while (q.next())
            m_known.insert(q.value(0).toString(), q.value(1).toString());
    }
    if (m_todo.isEmpty()) {
        compare();
        return;
    }
    const QString folder = m_todo.takeFirst();
    const QString path = folder.isEmpty() ? f->remote : remotePath(*f, folder);
    QNetworkRequest r = m_client->request(m_client->davUrl(m_client->filesRoot() + path));
    r.setRawHeader("Depth", "1");
    const int id = m_id;
    m_client->send("PROPFIND", r, Dav::propfindBody(), this, [this, id, folder](QNetworkReply *reply) {
        if (id != m_id)
            return;
        if (Client::status(reply) == 404 && folder.isEmpty()) {
            //% "The folder is no longer on the server"
            finish(qtTrId("cloudy-sync-nofolder"));
            return;
        }
        if (!Client::ok(reply)) {
            finish(Client::errorText(reply));
            return;
        }
        bool complete = false;
        const QList<FileEntry> entries = Dav::parse(reply->readAll(), m_client->filesRoot(), &complete);
        if (complete && !entries.isEmpty())
            listed(folder, entries);
        else
            finish(qtTrId("cloudy-err-answer"));
    });
}

void FolderSync::listed(const QString &folder, const QList<FileEntry> &entries)
{
    const Folder &f = *find(m_id);
    const QString self = folder.isEmpty() ? f.remote : remotePath(f, folder);
    const QString prefix = folder.isEmpty() ? QString() : folder + QLatin1Char('/');
    const auto unchanged = [this](const QString &path, const QString &etag) {
        if (etag.isEmpty() || m_known.value(path) != etag)
            return false;
        const QString below = path.isEmpty() ? QString() : path + QLatin1Char('/');
        for (auto i = m_before.lowerBound(below); i != m_before.end() && i.key().startsWith(below); ++i)
            m_server.insert(i.key(), i.value());
        for (auto i = m_known.lowerBound(path); i != m_known.end() && (i.key() == path || i.key().startsWith(below)); ++i)
            m_etags.insert(i.key(), i.value());
        return true;
    };
    bool found = false;
    for (const FileEntry &e : entries) {
        if (e.path == self) {
            found = e.isDir;
            if (unchanged(folder, e.etag)) {
                walk();
                return;
            }
            m_etags.insert(folder, e.etag);
        }
    }
    if (!found) { // a file, or an answer about something else
        finish(qtTrId("cloudy-sync-nofolder"));
        return;
    }
    for (const FileEntry &e : entries) {
        if (e.path == self || Dav::parentPath(e.path) != self || e.name.startsWith(QLatin1Char('.')))
            continue;
        const QString path = prefix + e.name;
        if (e.encrypted || Transfers::localPath(f.local, path).isEmpty()) {
            m_skipped = true;
        } else if (!e.isDir) {
            m_server.insert(path, SyncFile{e.etag, e.size, e.modified.toMSecsSinceEpoch() / 1000});
            m_entries.insert(path, e);
        } else if (!unchanged(path, e.etag)) {
            m_todo << path;
        }
    }
    walk();
}

void FolderSync::compare()
{
    Folder *f = find(m_id);
    // A memory card that was taken out is not a folder whose files were all deleted.
    if (!QFileInfo(f->local).isDir()) {
        //% "The folder on the phone is gone. Is the memory card missing?"
        finish(qtTrId("cloudy-sync-nolocal"));
        return;
    }
    QStringList links;
    const SyncFiles phone = filesOn(f->local, &links);
    // What has the name of a link on the phone would be written to wherever that leads.
    for (const QString &link : links) {
        for (SyncFiles *files : {&m_server, &m_before}) {
            for (const QString &path : files->keys()) {
                if (sameOrBelow(path, link))
                    files->remove(path);
            }
        }
        m_skipped = true;
    }
    const SyncPlan plan = SyncPlan::make(m_before, m_server, phone, f->both, (QDateTime::currentMSecsSinceEpoch() - settle) / 1000);
    for (auto i = plan.adopt.begin(); i != plan.adopt.end(); ++i)
        store(m_id, i.key(), i.value());
    for (const QString &path : plan.forget)
        forget(m_id, path);
    f->goneHere = plan.goneHere;
    f->goneThere = plan.goneThere;
    m_down = plan.down;
    m_up = plan.up;
    for (auto i = m_etags.begin(); i != m_etags.end(); ++i)
        m_made.insert(i.key());
    if (plan.later)
        m_soon.start(settle + 2000);
    if (m_down.isEmpty() && m_up.isEmpty()) {
        if (!plan.later && !plan.problems && !m_skipped && plan.goneHere.isEmpty() && plan.goneThere.isEmpty()) {
            m_transfers->beginWrite();
            QSqlQuery q(m_db);
            q.prepare(QStringLiteral("DELETE FROM sync_dirs WHERE folder = ?"));
            q.addBindValue(m_id);
            run(q);
            for (auto i = m_etags.begin(); i != m_etags.end(); ++i) {
                q.prepare(QStringLiteral("INSERT INTO sync_dirs (folder, path, etag) VALUES (?, ?, ?)"));
                q.addBindValue(m_id);
                q.addBindValue(i.key().isNull() ? QStringLiteral("") : i.key());
                q.addBindValue(i.value());
                run(q);
            }
        }
        //% "%n file(s) can't be synchronised: the name belongs to a folder on the other side"
        finish(plan.problems ? qtTrId("cloudy-sync-clash", plan.problems) : QString());
        return;
    }
    m_copied = m_failed = 0;
    m_waiting = true;
    emit changed();
    feed();
}

// Hands the work to the queue bit by bit: thousands of rows at once would slow everything down.
void FolderSync::feed()
{
    const Folder f = *find(m_id);
    for (int open = m_transfers->openOf(m_id); open < AtOnce && !m_making && !(m_down.isEmpty() && m_up.isEmpty()); ++open) {
        if (!m_down.isEmpty()) {
            const QString path = m_down.takeFirst();
            const bool known = m_before.contains(path);
            const SyncFile b = m_before.value(path);
            m_transfers->syncDownload(m_id, m_entries.value(path), Transfers::localPath(f.local, path),
                                      known ? QString::number(b.size) + QLatin1Char(':') + QString::number(b.mtime) : QString());
            continue;
        }
        const QString path = m_up.first();
        const int slash = path.lastIndexOf(QLatin1Char('/'));
        const QString folder = slash < 0 ? QString() : path.left(slash);
        if (!m_made.contains(folder)) {
            m_making = true;
            const int id = m_id;
            m_client->makeFolder(remotePath(f, folder), this, [this, id, folder](bool made) {
                if (id != m_id)
                    return;
                m_making = false;
                if (made) {
                    m_made.insert(folder);
                } else {
                    m_up.removeFirst();
                    ++m_failed;
                    //% "A folder can't be created on the server"
                    m_failure = qtTrId("cloudy-sync-nomkdir");
                }
                m_check.start(0);
            });
            return;
        }
        m_up.removeFirst();
        m_transfers->syncUpload(m_id, f.local + QLatin1Char('/') + path, remotePath(f, path),
                                m_server.value(path).etag);
    }
}

void FolderSync::check()
{
    if (!m_id || !m_waiting || m_making)
        return;
    if (!m_down.isEmpty() || !m_up.isEmpty()) {
        feed();
        return;
    }
    if (m_transfers->openOf(m_id))
        return;
    m_waiting = false;
    // Once more, to see that both sides are the same now; and for what changed meanwhile.
    if (!m_failed && m_copied && ++m_round < 5) {
        m_todo = QStringList{QString()};
        walk();
    } else {
        finish(m_failure);
    }
}

void FolderSync::finish(const QString &error)
{
    if (Folder *f = find(m_id)) {
        f->error = error;
        if (error.isEmpty()) {
            f->last = QDateTime::currentMSecsSinceEpoch();
            m_transfers->beginWrite();
            QSqlQuery q(m_db);
            q.prepare(QStringLiteral("UPDATE sync_folders SET last = ? WHERE id = ?"));
            q.addBindValue(f->last);
            q.addBindValue(f->id);
            run(q);
        }
    }
    m_id = 0;
    m_waiting = m_making = false;
    m_todo.clear();
    m_down.clear();
    m_up.clear();
    emit changed();
    QTimer::singleShot(0, this, &FolderSync::startNext);
}

// --- deletions, after the user decided

QVariantList FolderSync::deletions(int id) const
{
    QVariantList list;
    for (const Folder &f : m_folders) {
        if (f.id != id)
            continue;
        for (const QString &path : f.goneThere)
            list << QVariantMap{{QStringLiteral("path"), path}, {QStringLiteral("here"), false}};
        for (const QString &path : f.goneHere)
            list << QVariantMap{{QStringLiteral("path"), path}, {QStringLiteral("here"), true}};
    }
    return list;
}

void FolderSync::decide(int id, bool erase)
{
    Folder *f = find(id);
    if (!f || id == m_id || m_erasing.contains(id))
        return;
    const QStringList there = f->goneThere, here = f->goneHere;
    f->goneThere.clear();
    f->goneHere.clear();
    if (!erase) { // as if they had never been in step: then they are new on the side that has them
        for (const QString &path : there + here)
            forget(id, path);
        sync(id);
        return;
    }
    for (const QString &path : there) {
        const QString local = f->local + QLatin1Char('/') + path;
        QSqlQuery q(m_db);
        q.prepare(QStringLiteral("SELECT size, mtime FROM sync_files WHERE folder = ? AND path = ?"));
        q.addBindValue(id);
        q.addBindValue(path);
        // Only what the list showed: not a file that was changed since.
        if (!run(q) || !q.next()
            || Transfers::stamp(local) != q.value(0).toString() + QLatin1Char(':') + q.value(1).toString())
            continue;
        if (QFile::remove(local)) {
            forget(id, path);
            for (QString folder = QFileInfo(local).path(); folder.size() > f->local.size() && QDir().rmdir(folder);)
                folder = QFileInfo(folder).path();
        }
    }
    m_erasing.insert(id);
    emit changed();
    eraseThere(id, here);
}

void FolderSync::eraseThere(int id, const QStringList &paths)
{
    const Folder *f = find(id);
    if (!f)
        return;
    if (paths.isEmpty()) {
        m_erasing.remove(id);
        sync(id);
        return;
    }
    const QString path = paths.first();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("SELECT etag FROM sync_files WHERE folder = ? AND path = ?"));
    q.addBindValue(id);
    q.addBindValue(path);
    if (!run(q) || !q.next() || q.value(0).toString().isEmpty() || QFileInfo::exists(f->local + QLatin1Char('/') + path)) {
        eraseThere(id, paths.mid(1));
        return;
    }
    QNetworkRequest r = m_client->request(m_client->davUrl(m_client->filesRoot() + remotePath(*f, path)));
    r.setRawHeader("If-Match", q.value(0).toString().toUtf8()); // not a version nobody here has seen
    m_client->send("DELETE", r, QByteArray(), this, [this, id, paths, path](QNetworkReply *reply) {
        if (Client::ok(reply) || Client::status(reply) == 404)
            forget(id, path);
        if (Client::ok(reply) || Client::status(reply) >= 400)
            eraseThere(id, paths.mid(1));
        else
            eraseThere(id, QStringList()); // no connection: asks again
    });
}
