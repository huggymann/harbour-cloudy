// SPDX-License-Identifier: GPL-3.0-only
#include "autoupload.h"

#include <algorithm>

#include <QDateTime>
#include <QDir>
#include <QGuiApplication>
#include <QNetworkReply>
#include <QStandardPaths>
#include <QUrl>

#include "client.h"
#include "settings.h"
#include "transfers.h"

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
        m_busy = false;
        emit enabledChanged();
        scan();
    });
    if (auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance()))
        connect(app, &QGuiApplication::applicationStateChanged, this, &AutoUpload::scan);
}

QString AutoUpload::key(const char *name) const
{
    return QStringLiteral("autoupload-") + m_client->accountId() + QLatin1Char('/') + QLatin1String(name);
}

bool AutoUpload::enabled() const
{
    return m_client->ready() && m_settings->store().value(key("enabled")).toBool();
}

void AutoUpload::setEnabled(bool on)
{
    if (!m_client->ready() || on == enabled())
        return;
    m_settings->store().setValue(key("enabled"), on);
    if (on)
        m_settings->store().setValue(key("since"), QDateTime::currentMSecsSinceEpoch());
    emit enabledChanged();
    scan();
}

QStringList AutoUpload::folders() const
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

void AutoUpload::scan()
{
    if (m_busy || !enabled() || m_client->rejected())
        return;
    const QStringList dirs = folders();
    watch(dirs);
    const qint64 since = m_settings->store().value(key("since")).toLongLong();
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QFileInfoList files = newFiles(dirs, since, now - settle);
    // A video that is still being written is left for the next time.
    if (newFiles(dirs, since, now + 1).size() > files.size())
        m_later.start(settle + 1000);
    if (files.isEmpty())
        return;
    m_busy = true;
    m_client->send("MKCOL", m_client->request(m_client->davUrl(m_client->filesRoot() + folder())), QByteArray(), this,
                   [this, files](QNetworkReply *reply) {
        m_busy = false;
        if (!Client::ok(reply) && Client::status(reply) != 405) { // 405: it is there
            m_later.start(2 * 60 * 1000);
            return;
        }
        for (const QFileInfo &f : files)
            m_transfers->upload(QUrl::fromLocalFile(f.filePath()), folder());
        m_settings->store().setValue(key("since"), files.last().lastModified().toMSecsSinceEpoch());
    });
}
