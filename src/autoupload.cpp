// SPDX-License-Identifier: GPL-3.0-only
#include "autoupload.h"

#include <algorithm>

#include <QDateTime>
#include <QDir>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

#include "client.h"
#include "davparser.h"
#include "settings.h"
#include "transfers.h"

namespace {

const int AtOnce = 200; // files handed to the queue in one go
const QString Camera = QStringLiteral("camera");

QString text(const QVariantMap &rule, const char *key)
{
    return rule.value(QLatin1String(key)).toString();
}

qint64 number(const QVariantMap &rule, const char *key)
{
    return rule.value(QLatin1String(key)).toLongLong();
}

} // namespace

AutoUpload::AutoUpload(Client *client, Settings *settings, Transfers *transfers, QObject *parent)
    : QObject(parent)
    , m_client(client)
    , m_settings(settings)
    , m_transfers(transfers)
{
    m_later.setSingleShot(true);
    connect(&m_later, &QTimer::timeout, this, &AutoUpload::scan);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this]() { m_later.start(settle + 1000); });
    connect(client, &Client::accountChanged, this, [this]() {
        m_busy = m_more = false;
        emit changed();
        count();
        scan();
    });
    connect(transfers, &Transfers::changed, this, [this]() {
        if (m_more && !m_later.isActive() && m_transfers->openCount() < 20)
            m_later.start(0);
    });
    if (auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance()))
        connect(app, &QGuiApplication::applicationStateChanged, this, &AutoUpload::scan);
}

// --- the rules, in the settings as JSON. Beside what QML sees, each has three times in ms:
// "from": when it was switched on; "since": up to where new files are in the queue; "old": the same
// for the older files, if the user wants them.

QVariantList AutoUpload::rules() const
{
    if (!m_client->ready())
        return QVariantList();
    const QString group = QStringLiteral("autoupload-") + m_client->accountId() + QLatin1Char('/');
    QVariantList list = QJsonDocument::fromJson(m_settings->store().value(group + QStringLiteral("rules")).toByteArray())
                            .toVariant().toList();
    if (list.isEmpty()) { // before 1.1.0 there was only the camera
        const qint64 since = m_settings->store().value(group + QStringLiteral("since")).toLongLong();
        list << QVariantMap{{QStringLiteral("id"), Camera}, {QStringLiteral("source"), Camera},
                            {QStringLiteral("target"), QStringLiteral("/InstantUpload")}, // as in the Android app
                            {QStringLiteral("dates"), QString()},
                            {QStringLiteral("on"), m_settings->store().value(group + QStringLiteral("enabled")).toBool()},
                            {QStringLiteral("since"), since}, {QStringLiteral("from"), since}};
    }
    for (QVariant &v : list) {
        QVariantMap r = v.toMap();
        r.insert(QStringLiteral("missing"), text(r, "source") != Camera && !QFileInfo(text(r, "source")).isDir());
        v = r;
    }
    return list;
}

void AutoUpload::save(const QVariantList &rules)
{
    m_settings->store().setValue(QStringLiteral("autoupload-") + m_client->accountId() + QStringLiteral("/rules"),
                                 QJsonDocument::fromVariant(rules).toJson(QJsonDocument::Compact));
    emit changed();
}

QVariantMap AutoUpload::rule(const QString &id) const
{
    for (const QVariant &r : rules()) {
        if (text(r.toMap(), "id") == id)
            return r.toMap();
    }
    return QVariantMap();
}

void AutoUpload::store(const QVariantMap &rule)
{
    QVariantList list = rules();
    for (QVariant &r : list) {
        if (text(r.toMap(), "id") == text(rule, "id")) {
            r = rule;
            save(list);
            return;
        }
    }
    list << rule;
    save(list);
}

bool AutoUpload::enabled() const
{
    for (const QVariant &r : rules()) {
        if (r.toMap().value(QStringLiteral("on")).toBool())
            return true;
    }
    return false;
}

QString AutoUpload::add(const QString &source)
{
    const QString path = QDir::cleanPath(source);
    if (!m_client->ready() || !QFileInfo(path).isDir() || cameraFolders().contains(path))
        return QString();
    for (const QVariant &r : rules()) {
        if (text(r.toMap(), "source") == path)
            return QString();
    }
    const QString id = QUuid::createUuid().toString().mid(1, 8);
    store({{QStringLiteral("id"), id}, {QStringLiteral("source"), path},
           {QStringLiteral("target"), QLatin1Char('/') + QFileInfo(path).fileName()},
           {QStringLiteral("dates"), QString()}, {QStringLiteral("on"), false}});
    return id;
}

void AutoUpload::change(const QString &id, const QString &key, const QVariant &value)
{
    QVariantMap r = rule(id);
    if (r.isEmpty() || r.value(key) == value)
        return;
    r.insert(key, value);
    if (key == QLatin1String("on") && value.toBool()) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        r.insert(QStringLiteral("since"), now);
        r.insert(QStringLiteral("from"), now);
    }
    if (key == QLatin1String("on"))
        r.remove(QStringLiteral("old"));
    store(r);
    scan();
}

void AutoUpload::remove(const QString &id)
{
    QVariantList list = rules();
    for (int i = list.size() - 1; i >= 0; --i) {
        if (text(list.at(i).toMap(), "id") == id && id != Camera)
            list.removeAt(i);
    }
    save(list);
    count();
}

QVariantMap AutoUpload::older(const QString &id) const
{
    const QVariantMap r = rule(id);
    qint64 size = 0;
    int count = 0;
    if (r.value(QStringLiteral("on")).toBool()) {
        for (const QFileInfo &f : newFiles(folders(r), number(r, "old"), number(r, "from") + 1)) {
            ++count;
            size += f.size();
        }
    }
    return {{QStringLiteral("count"), count}, {QStringLiteral("size"), size},
            {QStringLiteral("running"), r.contains(QStringLiteral("old"))}};
}

void AutoUpload::uploadOlder(const QString &id)
{
    QVariantMap r = rule(id);
    if (!r.value(QStringLiteral("on")).toBool() || r.contains(QStringLiteral("old")))
        return;
    r.insert(QStringLiteral("old"), 0);
    store(r);
    scan();
}

QStringList AutoUpload::folders(const QVariantMap &rule) const
{
    return text(rule, "source") == Camera ? cameraFolders() : QStringList{text(rule, "source")};
}

QStringList AutoUpload::cameraFolders() const
{
    QStringList dirs{
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + QStringLiteral("/Camera"),
        QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + QStringLiteral("/Camera")};
    // The camera can save to a memory card: <cards>/<user>/<card>/Pictures/Camera.
    for (const QFileInfo &user : QDir(cards).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        for (const QFileInfo &card : QDir(user.filePath()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot))
            dirs << card.filePath() + QStringLiteral("/Pictures/Camera") << card.filePath() + QStringLiteral("/Videos/Camera");
    }
    return dirs;
}

void AutoUpload::watch(const QStringList &dirs)
{
    for (const QString &dir : dirs) {
        if (!m_watcher.directories().contains(dir) && QFileInfo(dir).isDir())
            m_watcher.addPath(dir);
    }
}

QFileInfoList AutoUpload::newFiles(const QStringList &dirs, qint64 since, qint64 until)
{
    QFileInfoList found;
    for (const QString &dir : dirs) {
        for (const QFileInfo &f : QDir(dir).entryInfoList(QDir::Files)) {
            const qint64 changed = f.lastModified().toMSecsSinceEpoch();
            if (changed > since && changed < until && f.size() > 0)
                found.append(f);
        }
    }
    std::sort(found.begin(), found.end(),
              [](const QFileInfo &a, const QFileInfo &b) { return a.lastModified() < b.lastModified(); });
    return found;
}

QString AutoUpload::targetFor(const QString &target, const QString &dates, const QDateTime &taken)
{
    return dates == QLatin1String("year") ? Dav::joinPath(target, taken.toString(QStringLiteral("yyyy")))
         : dates == QLatin1String("month") ? Dav::joinPath(target, taken.toString(QStringLiteral("yyyy/MM")))
                                            : target;
}

// --- running

void AutoUpload::scan()
{
    if (m_busy || !m_client->ready() || m_client->rejected())
        return;
    m_more = false;
    scanRule(0);
}

void AutoUpload::scanRule(int index)
{
    m_busy = false;
    const QVariantList list = rules();
    for (; index < list.size(); ++index) {
        const QVariantMap r = list.at(index).toMap();
        if (!r.value(QStringLiteral("on")).toBool())
            continue;
        const QStringList dirs = folders(r);
        watch(dirs);
        const QString id = text(r, "id");
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        const QFileInfoList files = newFiles(dirs, number(r, "since"), now - settle);
        // A video that is still being written is left for the next time.
        if (newFiles(dirs, number(r, "since"), now + 1).size() > files.size())
            m_later.start(settle + 1000);
        if (!files.isEmpty()) {
            upload(id, files, QStringLiteral("since"), index + 1);
            return;
        }
        if (!r.contains(QStringLiteral("old")))
            continue;
        const QFileInfoList older = newFiles(dirs, number(r, "old"), number(r, "from") + 1);
        if (older.isEmpty()) {
            QVariantMap done = r;
            done.remove(QStringLiteral("old"));
            done.insert(QStringLiteral("from"), 0); // no older ones any more
            store(done);
        } else if (m_transfers->openCount() > 50) {
            m_more = true;
        } else {
            upload(id, older, QStringLiteral("old"), index + 1);
            return;
        }
    }
    count();
}

void AutoUpload::count()
{
    int n = 0;
    for (const QVariant &v : rules()) {
        const QVariantMap r = v.toMap();
        if (!r.value(QStringLiteral("on")).toBool())
            continue;
        const QStringList dirs = folders(r);
        n += newFiles(dirs, number(r, "since"), QDateTime::currentMSecsSinceEpoch() + 1).size();
        if (r.contains(QStringLiteral("old")))
            n += newFiles(dirs, number(r, "old"), number(r, "from") + 1).size();
    }
    if (n == m_waiting)
        return;
    m_waiting = n;
    emit waitingChanged();
}

// Queues the oldest of the files and remembers up to where, under `cursor`; then the next rule.
void AutoUpload::upload(const QString &id, const QFileInfoList &all, const QString &cursor, int next)
{
    const auto time = [&all](int i) { return all.at(i).lastModified().toMSecsSinceEpoch(); };
    int count = qMin(all.size(), AtOnce);
    while (count < all.size() && time(count) == time(count - 1))
        ++count; // or the cursor would jump over them
    const QFileInfoList files = all.mid(0, count);
    const QVariantMap r = rule(id);
    QStringList targets, wanted;
    for (const QFileInfo &f : files) {
        targets << targetFor(text(r, "target"), text(r, "dates"), f.lastModified());
        if (!wanted.contains(targets.last()))
            wanted << targets.last();
    }
    const bool left = count < all.size();
    m_busy = true;
    makeFolders(wanted, [this, id, files, targets, cursor, next, left](bool made) {
        QVariantMap r = rule(id);
        if (!made) {
            m_later.start(2 * 60 * 1000);
        } else if (r.value(QStringLiteral("on")).toBool()) { // not switched off meanwhile
            for (int i = 0; i < files.size(); ++i)
                m_transfers->upload(QUrl::fromLocalFile(files.at(i).filePath()), targets.at(i));
            r.insert(cursor, files.last().lastModified().toMSecsSinceEpoch());
            store(r);
            if (cursor == QLatin1String("old"))
                m_more = true;
            else if (left)
                m_later.start(0);
        }
        scanRule(next);
    });
}

void AutoUpload::makeFolders(QStringList folders, std::function<void(bool)> done)
{
    if (folders.isEmpty()) {
        done(true);
        return;
    }
    const QString first = folders.takeFirst();
    m_client->makeFolder(first, this, [this, folders, done](bool made) {
        if (made)
            makeFolders(folders, done);
        else
            done(false);
    });
}
