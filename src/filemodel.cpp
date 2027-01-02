// SPDX-License-Identifier: GPL-3.0-only
#include "filemodel.h"

#include <algorithm>

#include <QCollator>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>

#include "client.h"
#include "settings.h"

namespace {
Client *client = nullptr;
Settings *settings = nullptr;
} // namespace

void FileModel::setShared(Client *c, Settings *s)
{
    client = c;
    settings = s;
}

static QString cacheDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/lists");
}

void FileModel::clearCache(const QString &accountId)
{
    if (accountId.isEmpty())
        return;
    QDir(cacheDir() + QLatin1Char('/') + accountId).removeRecursively();
    // Up to 0.3.2 the lists of all accounts were here together.
    QDir all(cacheDir());
    for (const QString &name : all.entryList(QDir::Files))
        all.remove(name);
}

FileModel::FileModel(QObject *parent)
    : QAbstractListModel(parent)
{
    if (!client)
        return;
    connect(client, &Client::folderChanged, this, [this](const QString &folder) {
        if (isFolder() ? folder == m_path
                       : (m_view == QLatin1String("trash")) == (folder == QLatin1String("trash")))
            refreshSoon();
    });
    m_later.setSingleShot(true);
    connect(&m_later, &QTimer::timeout, this, [this]() {
        if (m_reply)
            refreshSoon(); // let it finish first
        else
            refresh();
    });
    connect(client, &Client::infoChanged, this, [this]() { // the server answers again
        if (!m_error.isEmpty() && !busy())
            refreshSoon();
    });
    connect(settings, &Settings::sortByChanged, this, &FileModel::apply);
    connect(settings, &Settings::sortDescendingChanged, this, &FileModel::apply);
    connect(settings, &Settings::showHiddenChanged, this, &FileModel::apply);
    connect(settings, &Settings::foldersFirstChanged, this, &FileModel::apply);
    connect(settings, &Settings::favoritesFirstChanged, this, &FileModel::apply);
}

int FileModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_entries.size();
}

QVariant FileModel::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= m_entries.size())
        return QVariant();
    const FileEntry &e = m_entries.at(index.row());
    switch (role) {
    case EntryRole: return e.toMap();
    case NameRole: return e.name;
    case SelectedRole: return m_selected.contains(e.path);
    case DayRole: return e.modified.toLocalTime().date();
    default: return QVariant();
    }
}

QHash<int, QByteArray> FileModel::roleNames() const
{
    return {{EntryRole, "entry"}, {NameRole, "name"}, {SelectedRole, "selected"}, {DayRole, "day"}};
}

bool FileModel::canCreate() const
{
    return isFolder() && m_folder.permissions.contains(QLatin1String("CK"));
}

bool FileModel::isFolder() const
{
    return m_view == QLatin1String("files") || m_view == QLatin1String("personal");
}

bool FileModel::isSearch() const
{
    return !isFolder() && m_view != QLatin1String("album") && m_view != QLatin1String("team")
        && m_view != QLatin1String("trash") && m_view != QLatin1String("favorites");
}

QString FileModel::root() const
{
    return m_view == QLatin1String("trash") ? client->trashRoot()
         : m_view == QLatin1String("album") ? client->photosRoot()
         : m_view == QLatin1String("team")  ? client->teamRoot()
                                            : client->filesRoot();
}

QString FileModel::cacheFile() const
{
    const QByteArray key = (m_view + QLatin1Char('\n') + m_path + QLatin1Char('\n') + QString::number(m_limit)).toUtf8();
    return cacheDir() + QLatin1Char('/') + client->accountId() + QLatin1Char('/')
        + QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha1).toHex());
}

// At once after a single change, but during many of them (uploads, deleting a selection) not for
// each: most views search the whole account.
void FileModel::refreshSoon()
{
    const int pause = isFolder() ? 1000 : 3000;
    if (!m_later.isActive())
        m_later.start(!m_reply && (!m_sinceRefresh.isValid() || m_sinceRefresh.elapsed() > pause) ? 100 : pause);
}

void FileModel::refresh()
{
    if (!client || !client->ready())
        return;
    m_later.stop();
    m_sinceRefresh.start();
    if (QNetworkReply *old = m_reply) {
        m_reply = nullptr; // first: aborting answers at once, and that is no error to show
        old->abort();
    }
    const bool search = m_view == QLatin1String("search");
    if (search && m_query.trimmed().isEmpty() && m_type.isEmpty() && m_days <= 0) {
        m_all.clear();
        m_shown.clear();
        m_loaded = m_more = false;
        apply();
        emit stateChanged();
        return;
    }
    if (!m_loaded && !search) {
        QFile cached(cacheFile());
        if (cached.open(QIODevice::ReadOnly))
            accept(cached.readAll(), true);
    }

    QByteArray verb = "PROPFIND";
    QByteArray body = Dav::propfindBody();
    QNetworkRequest request;
    if (isFolder() || m_view == QLatin1String("album")) {
        request = client->request(client->davUrl(root() + m_path));
        if (m_view == QLatin1String("album"))
            body = Dav::albumBody();
    } else if (m_view == QLatin1String("team")) {
        request = client->request(client->davUrl(root() + QLatin1Char('/')));
        body = Dav::teamBody();
    } else if (m_view == QLatin1String("trash")) {
        request = client->request(client->davUrl(root() + QLatin1Char('/')));
        body = Dav::trashBody();
    } else if (m_view == QLatin1String("favorites")) {
        request = client->request(client->davUrl(root() + QLatin1Char('/')));
        verb = "REPORT";
        body = Dav::favoritesBody();
    } else {
        request = client->request(client->davUrl(QStringLiteral("/remote.php/dav/")));
        verb = "SEARCH";
        body = Dav::searchBody(client->user(), m_view, m_query.trimmed(), m_limit, m_path, m_type,
                               m_days > 0 ? QDateTime::currentDateTime().addDays(-m_days) : QDateTime());
        request.setRawHeader("Content-Type", "text/xml; charset=utf-8");
    }
    if (verb == "PROPFIND")
        request.setRawHeader("Depth", "1");

    m_error.clear();
    QNetworkReply *reply = client->send(verb, request, body, this, [this, search](QNetworkReply *r) {
        if (r != m_reply)
            return; // a newer request took over
        m_reply = nullptr;
        m_error = Client::errorText(r);
        if (m_error.isEmpty()) {
            const QByteArray xml = r->readAll();
            const QString cache = cacheFile(); // a listener may raise the limit
            accept(xml, false);
            if (m_error.isEmpty() && !search) {
                QDir().mkpath(QFileInfo(cache).path());
                QSaveFile file(cache);
                if (file.open(QIODevice::WriteOnly) && file.write(xml) == xml.size())
                    file.commit();
            }
        }
        emit stateChanged();
    });
    m_reply = reply;
    emit stateChanged();
}

void FileModel::accept(const QByteArray &xml, bool fromCache)
{
    if (m_loaded && xml == m_shown) {
        m_more = !fromCache && isSearch() && m_all.size() >= m_limit;
        return;
    }
    bool ok = false;
    QList<FileEntry> entries = Dav::parse(xml, root(), &ok);
    if (!ok) {
        if (!fromCache) {
            //% "The server's answer could not be read"
            m_error = qtTrId("cloudy-err-answer");
        }
        return;
    }
    const QString self = isFolder() || m_view == QLatin1String("album") ? m_path : QStringLiteral("/");
    for (int i = entries.size() - 1; i >= 0; --i) {
        if (entries.at(i).path == self)
            m_folder = entries.takeAt(i);
    }
    if (m_view == QLatin1String("team")) {
        for (FileEntry &e : entries) {
            if (!e.originalPath.isEmpty())
                e.path = e.originalPath; // from here on an ordinary folder
            e.permissions.remove(QRegExp(QStringLiteral("[DNV]"))); // the team's, not the user's to delete
        }
    }
    m_all = entries;
    // Counted before hidden files are left out. A stored list is asked for again anyway.
    m_more = !fromCache && isSearch() && m_all.size() >= m_limit;
    m_shown = xml;
    m_loaded = true;
    apply();
    emit stateChanged();
}

void FileModel::sort(QList<FileEntry> &entries, const QString &by, bool descending, bool foldersFirst,
                     bool favoritesFirst)
{
    QCollator collator;
    collator.setNumericMode(true); // "2" before "10"
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::stable_sort(entries.begin(), entries.end(), [&](const FileEntry &a, const FileEntry &b) {
        if (favoritesFirst && a.favorite != b.favorite)
            return a.favorite;
        if (foldersFirst && a.isDir != b.isDir)
            return a.isDir;
        if (by == QLatin1String("date") && a.modified != b.modified)
            return descending ? a.modified > b.modified : a.modified < b.modified;
        if (by == QLatin1String("size") && a.size != b.size)
            return descending ? a.size > b.size : a.size < b.size;
        const int c = collator.compare(a.name, b.name);
        return descending ? c > 0 : c < 0;
    });
}

void FileModel::apply()
{
    QList<FileEntry> entries;
    QSet<QString> present;
    for (const FileEntry &e : m_all) {
        if ((m_foldersOnly && !e.isDir) || (!settings->showHidden() && e.name.startsWith(QLatin1Char('.'))))
            continue;
        if (m_view == QLatin1String("personal")
            && (e.permissions.contains(QLatin1Char('S')) || e.mount == QLatin1String("shared") || e.mount == QLatin1String("group")))
            continue;
        entries.append(e);
        present.insert(e.path);
    }
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    if (isFolder() || m_view == QLatin1String("favorites") || m_view == QLatin1String("team"))
        sort(entries, settings->sortBy(), settings->sortDescending(), settings->foldersFirst(),
             settings->favoritesFirst() && isFolder());
    else if (m_view == QLatin1String("audio")) // albums are folders, their songs numbered
        std::stable_sort(entries.begin(), entries.end(), [&collator](const FileEntry &a, const FileEntry &b) {
            const int c = collator.compare(Dav::parentPath(a.path), Dav::parentPath(b.path));
            return c ? c < 0 : collator.compare(a.name, b.name) < 0;
        });
    else // the views ordered by time
        sort(entries, QStringLiteral("date"), true, false, false);
    beginResetModel();
    m_entries = entries;
    m_selected.intersect(present);
    endResetModel();
    emit countChanged();
    emit selectionChanged();
}

QVariantList FileModel::monthRows(int columns) const
{
    return monthRows(m_entries, columns);
}

QVariantList FileModel::monthRows(const QList<FileEntry> &entries, int columns)
{
    const auto monthOf = [&entries](int row) {
        const QDate day = entries.at(row).modified.toLocalTime().date();
        return QDate(day.year(), day.month(), 1);
    };
    QVariantList rows;
    QDate last;
    for (int first = 0, count = 0; first < entries.size(); first += count) {
        const QDate month = monthOf(first);
        count = 1;
        while (count < columns && first + count < entries.size() && monthOf(first + count) == month)
            ++count;
        rows.append(QVariantMap{{QStringLiteral("day"), first == 0 || month != last ? QVariant(QDateTime(month)) : QVariant()},
                                {QStringLiteral("first"), first}, {QStringLiteral("count"), count}});
        last = month;
    }
    return rows;
}

QVariantMap FileModel::get(int row) const
{
    return row >= 0 && row < m_entries.size() ? m_entries.at(row).toMap() : QVariantMap();
}

int FileModel::rowOf(const QString &path) const
{
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries.at(i).path == path)
            return i;
    }
    return -1;
}

QObject *FileModel::images() const
{
    auto *model = new FileModel;
    if (client) { // it stays as it is
        client->disconnect(model);
        settings->disconnect(model);
    }
    for (const FileEntry &e : m_entries) {
        if (!e.isDir && e.hasPreview && e.mime.startsWith(QLatin1String("image/")))
            model->m_entries.append(e);
    }
    return model;
}

QVariantList FileModel::tracks() const
{
    QVariantList list;
    for (const FileEntry &e : m_entries) {
        if (!e.isDir && e.mime.startsWith(QLatin1String("audio/")))
            list.append(e.toMap());
    }
    return list;
}

void FileModel::toggleSelected(int row)
{
    if (row < 0 || row >= m_entries.size())
        return;
    const QString path = m_entries.at(row).path;
    if (!m_selected.remove(path))
        m_selected.insert(path);
    emit dataChanged(index(row), index(row), {SelectedRole});
    emit selectionChanged();
}

bool FileModel::isSelected(int row) const
{
    return row >= 0 && row < m_entries.size() && m_selected.contains(m_entries.at(row).path);
}

void FileModel::selectAll()
{
    for (const FileEntry &e : m_entries)
        m_selected.insert(e.path);
    if (!m_entries.isEmpty())
        emit dataChanged(index(0), index(m_entries.size() - 1), {SelectedRole});
    emit selectionChanged();
}

void FileModel::clearSelection()
{
    m_selected.clear();
    if (!m_entries.isEmpty())
        emit dataChanged(index(0), index(m_entries.size() - 1), {SelectedRole});
    emit selectionChanged();
}

QVariantList FileModel::selection() const
{
    QVariantList list;
    for (const FileEntry &e : m_entries) {
        if (m_selected.contains(e.path))
            list.append(e.toMap());
    }
    return list;
}
