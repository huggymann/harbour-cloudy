// SPDX-License-Identifier: GPL-3.0-only
// One network access manager for the app, our User-Agent and a time limit.
#ifndef CLOUDY_HTTP_H
#define CLOUDY_HTTP_H

#include <QMap>
#include <QSslCertificate>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

namespace Http {

QNetworkAccessManager *manager();
QString userAgent(); // "Cloudy/<version> (Sailfish OS)"
// Aborts the reply when it shows no progress for msec (Qt 5.6 has no transfer timeout).
void setTimeout(QNetworkReply *reply, int msec);

// Certificates no authority vouches for, but the user does (docs/decisions/0009): server
// ("host:port") → SHA-256 of exactly the certificate that was accepted. From any thread.
void setTrusted(const QMap<QString, QByteArray> &fingerprints);
QByteArray trusted(const QString &server);
QString serverKey(const QUrl &url);
// The certificate `url`'s server was last refused for; null if there is none.
QSslCertificate refused(const QUrl &url);
// Lets `manager` talk to the servers in the list above, and to no others.
void checkCertificates(QNetworkAccessManager *manager);

} // namespace Http

#endif
