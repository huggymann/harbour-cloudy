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
    m_timer.setInterval(2 * 60 * 1000);
    connect(&m_timer, &QTimer::timeout, this, &AutoUpload::scan);
    m_timer.start();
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
    const QStringList dirs{
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + QStringLiteral("/Camera"),
        QStandardPaths::writableLocation(QStandardPaths::MoviesLocation) + QStringLiteral("/Camera")};
    // The last seconds are left for the next time: a video may still be written.
    const QFileInfoList files = newFiles(dirs, m_settings->store().value(key("since")).toLongLong(),
                                         QDateTime::currentMSecsSinceEpoch() - 10000);
    if (files.isEmpty())
        return;
    m_busy = true;
    m_client->send("MKCOL", m_client->request(m_client->davUrl(m_client->filesRoot() + folder())), QByteArray(), this,
                   [this, files](QNetworkReply *reply) {
        m_busy = false;
        if (!Client::ok(reply) && Client::status(reply) != 405) // 405: it is there
            return; // tried again at the next scan
        for (const QFileInfo &f : files)
            m_transfers->upload(QUrl::fromLocalFile(f.filePath()), folder());
        m_settings->store().setValue(key("since"), files.last().lastModified().toMSecsSinceEpoch());
    });
}
