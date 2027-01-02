// SPDX-License-Identifier: GPL-3.0-only
#include "http.h"

#include "errorlog.h"

#include <QCoreApplication>
#include <QNetworkAccessManager>
#include <QMutex>
#include <QNetworkReply>
#include <QSslConfiguration>
#include <QTimer>
#include <QUrl>

namespace {
QMutex certificates;
QMap<QString, QByteArray> accepted;
QMap<QString, QSslCertificate> rejected;
} // namespace

namespace Http {

QNetworkAccessManager *manager()
{
    static QNetworkAccessManager *nam = nullptr;
    if (!nam) {
        nam = new QNetworkAccessManager(QCoreApplication::instance());
        checkCertificates(nam);
        QObject::connect(nam, &QNetworkAccessManager::finished, nam, &ErrorLog::addReply);
    }
    // Qt refuses to send anything when Sailfish reports no Wi-Fi or mobile data, although the
    // server may be reachable over USB, Ethernet or a VPN. Let the request itself find out.
    nam->setNetworkAccessible(QNetworkAccessManager::Accessible);
    return nam;
}

QString userAgent()
{
    return QStringLiteral("Cloudy/%1 (Sailfish OS)").arg(QCoreApplication::applicationVersion());
}

void setTimeout(QNetworkReply *reply, int msec)
{
    auto *timer = new QTimer(reply);
    timer->setSingleShot(true);
    timer->setInterval(msec);
    QObject::connect(timer, &QTimer::timeout, reply, [reply]() {
        reply->setProperty("timedOut", true); // no other way to tell it from a request Cloudy gave up
        reply->abort();
    });
    QObject::connect(reply, &QNetworkReply::downloadProgress, timer,
                     static_cast<void (QTimer::*)()>(&QTimer::start));
    QObject::connect(reply, &QNetworkReply::uploadProgress, timer,
                     static_cast<void (QTimer::*)()>(&QTimer::start));
    QObject::connect(reply, &QNetworkReply::finished, timer, &QTimer::stop);
    timer->start();
}

QString serverKey(const QUrl &url)
{
    return url.host().toLower() + QLatin1Char(':') + QString::number(url.port(443));
}

void setTrusted(const QMap<QString, QByteArray> &fingerprints)
{
    QMutexLocker lock(&certificates);
    accepted = fingerprints;
}

QByteArray trusted(const QString &server)
{
    QMutexLocker lock(&certificates);
    return accepted.value(server);
}

QSslCertificate refused(const QUrl &url)
{
    QMutexLocker lock(&certificates);
    return rejected.value(serverKey(url));
}

void checkCertificates(QNetworkAccessManager *manager)
{
    // Asked during the handshake, before anything of the request is sent.
    QObject::connect(manager, &QNetworkAccessManager::sslErrors, manager,
                     [](QNetworkReply *reply, const QList<QSslError> &) {
        const QSslCertificate certificate = reply->sslConfiguration().peerCertificate();
        if (certificate.isNull())
            return;
        const QString server = serverKey(reply->url());
        QMutexLocker lock(&certificates);
        // Exactly the accepted certificate: then its name, age and issuer don't matter.
        if (certificate.digest(QCryptographicHash::Sha256) == accepted.value(server))
            reply->ignoreSslErrors();
        else
            rejected.insert(server, certificate);
    });
}

} // namespace Http
