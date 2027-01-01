// SPDX-License-Identifier: GPL-3.0-only
// One network access manager for the app, our User-Agent and a time limit.
#ifndef CLOUDY_HTTP_H
#define CLOUDY_HTTP_H

#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

namespace Http {

QNetworkAccessManager *manager();
QString userAgent(); // "Cloudy/<version> (Sailfish OS)"
// Aborts the reply when it shows no progress for msec (Qt 5.6 has no transfer timeout).
void setTimeout(QNetworkReply *reply, int msec);

} // namespace Http

#endif
