// SPDX-License-Identifier: GPL-3.0-only
#include "accounts.h"

#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>

#include "client.h"
#include "filemodel.h"
#include "http.h"
#include "secretstore.h"
#include "settings.h"

namespace {

QUrl parseAddress(const QString &address)
{
    QString s = address.trimmed();
    if (!s.contains(QLatin1String("://")))
        s.prepend(QLatin1String("https://"));
    while (s.endsWith(QLatin1Char('/')))
        s.chop(1);
    if (s.endsWith(QLatin1String("/index.php")))
        s.chop(10);
    QUrl url(s);
    url.setUserInfo(QString());
    url.setQuery(QString());
    url.setFragment(QString());
    return url;
}

bool usable(const QUrl &url)
{
    return url.isValid() && !url.host().isEmpty()
        && (url.scheme() == QLatin1String("https") || url.scheme() == QLatin1String("http"));
}

QVariantMap find(const QVariantList &list, const QString &id)
{
    for (const QVariant &a : list) {
        if (a.toMap().value(QStringLiteral("id")).toString() == id)
            return a.toMap();
    }
    return QVariantMap();
}

QNetworkRequest authorized(const QString &url, const QString &login, const QString &password)
{
    QNetworkRequest r{QUrl(url)};
    r.setRawHeader("User-Agent", Http::userAgent().toUtf8());
    r.setRawHeader("OCS-APIRequest", "true");
    r.setRawHeader("Authorization", "Basic " + (login + QLatin1Char(':') + password).toUtf8().toBase64());
    r.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    r.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    return r;
}

} // namespace

Accounts::Accounts(Client *client, Settings *settings, QObject *parent)
    : QObject(parent)
    , m_client(client)
    , m_settings(settings)
    , m_secrets(new SecretStore(this))
{
    const QByteArray json = settings->store().value(QStringLiteral("accounts/list")).toByteArray();
    m_list = QJsonDocument::fromJson(json).toVariant().toList();
    m_current = settings->store().value(QStringLiteral("accounts/current")).toString();
    if (find(m_list, m_current).isEmpty())
        m_current = m_list.isEmpty() ? QString() : m_list.first().toMap().value(QStringLiteral("id")).toString();

    const QVariantMap trusted = QJsonDocument::fromJson(
        settings->store().value(QStringLiteral("accounts/certificates")).toByteArray()).toVariant().toMap();
    for (auto i = trusted.begin(); i != trusted.end(); ++i)
        m_trusted.insert(i.key(), QByteArray::fromHex(i.value().toByteArray()));
    Http::setTrusted(m_trusted);

    m_pollTimer.setInterval(2000);
    m_pollTimer.setSingleShot(true);
    connect(&m_pollTimer, &QTimer::timeout, this, &Accounts::poll);

    connect(m_secrets, &SecretStore::loaded, this, [this](const QString &id, const QByteArray &data, const QString &) {
        const QJsonObject secret = QJsonDocument::fromJson(data).object();
        const QString password = secret.value(QStringLiteral("password")).toString();
        if (m_removed.contains(id)) {
            const QString server = m_removed.take(id);
            if (find(m_list, id).isEmpty() && m_pending.value(QStringLiteral("id")) != id) { // not logged in again
                m_secrets->clear(id);
                revoke(server, secret.value(QStringLiteral("login")).toString(), password);
            }
            return;
        }
        if (id != m_current)
            return;
        const QVariantMap account = find(m_list, id);
        m_client->setAccount(id, account.value(QStringLiteral("server")).toString(),
                             account.value(QStringLiteral("user")).toString(),
                             secret.value(QStringLiteral("login")).toString(), password);
        setState(password.isEmpty() ? QStringLiteral("locked") : QStringLiteral("ready"));
    });
    connect(m_secrets, &SecretStore::saved, this, [this](const QString &id, bool ok) {
        if (m_pending.isEmpty() || id != m_pending.value(QStringLiteral("id")).toString())
            return;
        const QVariantMap account = m_pending;
        const QString password = m_pendingPassword;
        m_pending.clear();
        m_pendingPassword.clear();
        if (!ok) {
            //% "Sailfish could not store the password safely, so you were not logged in"
            setLogin(QString(), qtTrId("cloudy-login-secrets"));
            return;
        }
        for (int i = m_list.size() - 1; i >= 0; --i) { // logging in again replaces the account
            if (m_list.at(i).toMap().value(QStringLiteral("id")) == id)
                m_list.removeAt(i);
        }
        m_list.append(account);
        m_current = id;
        store();
        m_client->setAccount(id, account.value(QStringLiteral("server")).toString(),
                             account.value(QStringLiteral("user")).toString(), m_pendingLogin, password);
        setLogin(QString());
        if (m_state == QLatin1String("ready"))
            emit loggedIn(); // a further account; otherwise the change of state says it
        else
            setState(QStringLiteral("ready"));
    });
    connect(m_client, &Client::unauthorized, this, [this]() { setState(QStringLiteral("locked")); });
    connect(m_client, &Client::handshakeFailed, this, [this](const QUrl &url) {
        const QVariantMap certificate = describe(url);
        const QByteArray fingerprint = certificate.value(QStringLiteral("fingerprint")).toByteArray();
        // Only where one was accepted before: elsewhere it is a hotspot's login page, or an attack.
        if (!certificate.value(QStringLiteral("changed")).toBool() || fingerprint == m_asked)
            return;
        m_asked = fingerprint;
        emit certificateChanged(certificate);
    });
}

void Accounts::start()
{
    if (m_current.isEmpty())
        setState(QStringLiteral("none"));
    else
        m_secrets->load(m_current);
}

QVariantMap Accounts::describe(const QUrl &url) const
{
    const QSslCertificate c = Http::refused(url);
    if (c.isNull())
        return QVariantMap();
    const QString server = Http::serverKey(url);
    return {{QStringLiteral("server"), server},
            {QStringLiteral("fingerprint"), QString::fromLatin1(c.digest(QCryptographicHash::Sha256).toHex()).toUpper()},
            {QStringLiteral("name"), c.subjectInfo(QSslCertificate::CommonName).join(QStringLiteral(", "))},
            {QStringLiteral("issuer"), c.issuerInfo(QSslCertificate::CommonName).join(QStringLiteral(", "))},
            {QStringLiteral("until"), c.expiryDate()}, {QStringLiteral("changed"), m_trusted.contains(server)}};
}

void Accounts::trust(const QString &server, const QString &fingerprint)
{
    m_trusted.insert(server, QByteArray::fromHex(fingerprint.toLatin1()));
    saveTrusted();
}

void Accounts::saveTrusted()
{
    QVariantMap map;
    for (auto i = m_trusted.begin(); i != m_trusted.end(); ++i)
        map.insert(i.key(), QString::fromLatin1(i.value().toHex()));
    m_settings->store().setValue(QStringLiteral("accounts/certificates"), QJsonDocument::fromVariant(map).toJson(QJsonDocument::Compact));
    m_settings->store().sync();
    Http::setTrusted(m_trusted);
}

void Accounts::setState(const QString &state)
{
    if (state == m_state)
        return;
    m_state = state;
    emit stateChanged();
}

void Accounts::setLogin(const QString &state, const QString &error)
{
    m_loginState = state;
    m_loginError = error;
    m_certificate.clear();
    emit loginChanged();
}

void Accounts::store()
{
    m_settings->store().setValue(QStringLiteral("accounts/list"),
                                 QJsonDocument::fromVariant(m_list).toJson(QJsonDocument::Compact));
    m_settings->store().setValue(QStringLiteral("accounts/current"), m_current);
    m_settings->store().sync();
    emit changed();
}

bool Accounts::isPlainHttp(const QString &address)
{
    return address.trimmed().startsWith(QLatin1String("http://"), Qt::CaseInsensitive);
}

void Accounts::findServer(const QUrl &base, int redirects, std::function<void(const QString &)> found)
{
    const int attempt = m_attempt;
    QNetworkRequest r(QUrl(base.toString() + QStringLiteral("/status.php")));
    r.setRawHeader("User-Agent", Http::userAgent().toUtf8());
    QNetworkReply *reply = Http::manager()->get(r);
    Http::setTimeout(reply, 20000);
    connect(reply, &QNetworkReply::finished, this, [this, reply, base, redirects, found, attempt]() {
        reply->deleteLater();
        if (attempt != m_attempt)
            return;
        QUrl target = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
        if (!target.isEmpty() && redirects > 0) {
            target = reply->url().resolved(target);
            QString path = target.path();
            const bool downgrade = base.scheme() == QLatin1String("https") && target.scheme() != base.scheme();
            if (!downgrade && usable(target) && path.endsWith(QLatin1String("/status.php"))) {
                path.chop(11);
                target.setPath(path);
                target.setQuery(QString());
                findServer(target, redirects - 1, found);
                return;
            }
        }
        const QJsonObject status = QJsonDocument::fromJson(reply->readAll()).object();
        if (status.value(QStringLiteral("installed")).toBool()) {
            found(base.toString());
            return;
        }
        const QString error = Client::errorText(reply);
        const QVariantMap certificate = describe(reply->url());
        if (reply->error() == QNetworkReply::SslHandshakeFailedError && !certificate.isEmpty()) {
            m_loginState.clear();
            m_loginError = error;
            m_certificate = certificate;
            emit loginChanged();
            return;
        }
        //% "There is no Nextcloud at this address"
        setLogin(QString(), Client::status(reply) && Client::status(reply) != 503
                                ? qtTrId("cloudy-login-noserver") : error);
    });
}

void Accounts::login(const QString &address)
{
    cancelLogin();
    const QUrl url = parseAddress(address);
    if (!usable(url)) {
        //% "This is not a server address"
        setLogin(QString(), qtTrId("cloudy-login-address"));
        return;
    }
    setLogin(QStringLiteral("connecting"));
    findServer(url, 5, [this](const QString &server) {
        m_server = server;
        const int attempt = m_attempt;
        QNetworkRequest r(QUrl(server + QStringLiteral("/index.php/login/v2")));
        // Shown in the server's list of devices.
        r.setRawHeader("User-Agent", Http::userAgent().toUtf8());
        r.setRawHeader("Content-Type", "application/x-www-form-urlencoded");
        QNetworkReply *reply = Http::manager()->post(r, QByteArray());
        Http::setTimeout(reply, 20000);
        connect(reply, &QNetworkReply::finished, this, [this, reply, attempt]() {
            reply->deleteLater();
            if (attempt != m_attempt)
                return;
            const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
            const QJsonObject p = o.value(QStringLiteral("poll")).toObject();
            const QUrl page(o.value(QStringLiteral("login")).toString());
            m_pollUrl = QUrl(p.value(QStringLiteral("endpoint")).toString());
            m_pollToken = p.value(QStringLiteral("token")).toString().toLatin1();
            // The app password comes from there: never over HTTP if the server was reached by HTTPS.
            const bool secure = !m_server.startsWith(QLatin1String("https:"))
                || (m_pollUrl.scheme() == QLatin1String("https") && page.scheme() == QLatin1String("https"));
            if (!Client::ok(reply) || !usable(page) || !usable(m_pollUrl) || m_pollToken.isEmpty() || !secure) {
                //% "This server can't log in through the browser. Use an app password instead"
                setLogin(QString(), qtTrId("cloudy-login-noflow"));
                return;
            }
            setLogin(QStringLiteral("browser"));
            emit openBrowser(page);
            m_pollTimer.start();
        });
    });
}

void Accounts::poll()
{
    const int attempt = m_attempt;
    QNetworkRequest r(m_pollUrl);
    r.setRawHeader("User-Agent", Http::userAgent().toUtf8());
    r.setRawHeader("Content-Type", "application/x-www-form-urlencoded");
    QNetworkReply *reply = Http::manager()->post(r, "token=" + QUrl::toPercentEncoding(QString::fromLatin1(m_pollToken)));
    Http::setTimeout(reply, 20000);
    connect(reply, &QNetworkReply::finished, this, [this, reply, attempt]() {
        reply->deleteLater();
        if (attempt != m_attempt)
            return;
        if (!Client::ok(reply)) { // 404 until the user has confirmed; network gaps are normal too
            m_pollTimer.start();
            return;
        }
        const QJsonObject o = QJsonDocument::fromJson(reply->readAll()).object();
        verify(m_server, o.value(QStringLiteral("loginName")).toString(),
               o.value(QStringLiteral("appPassword")).toString());
    });
}

void Accounts::loginWithPassword(const QString &address, const QString &user, const QString &password)
{
    cancelLogin();
    const QUrl url = parseAddress(address);
    if (!usable(url)) {
        setLogin(QString(), qtTrId("cloudy-login-address"));
        return;
    }
    setLogin(QStringLiteral("connecting"));
    findServer(url, 5, [this, user, password](const QString &server) { verify(server, user.trimmed(), password); });
}

void Accounts::verify(const QString &server, const QString &login, const QString &password)
{
    setLogin(QStringLiteral("saving"));
    const int attempt = m_attempt;
    // The login name may be an e-mail address; files are below the user id.
    QNetworkReply *reply = Http::manager()->get(
        authorized(server + QStringLiteral("/ocs/v2.php/cloud/user?format=json"), login, password));
    Http::setTimeout(reply, 20000);
    connect(reply, &QNetworkReply::finished, this, [this, reply, attempt, server, login, password]() {
        reply->deleteLater();
        if (attempt != m_attempt)
            return;
        const QJsonObject data = QJsonDocument::fromJson(reply->readAll()).object()
            .value(QStringLiteral("ocs")).toObject().value(QStringLiteral("data")).toObject();
        const QString user = data.value(QStringLiteral("id")).toString();
        if (!Client::ok(reply) || user.isEmpty()) {
            //% "User name or app password is wrong"
            setLogin(QString(), Client::status(reply) == 401 ? qtTrId("cloudy-login-wrong") : Client::errorText(reply));
            return;
        }
        const QByteArray key = (server + QLatin1Char('\n') + user).toUtf8();
        const QString id = QLatin1Char('a')
            + QString::fromLatin1(QCryptographicHash::hash(key, QCryptographicHash::Sha1).toHex().left(16));
        const QString name = data.value(QStringLiteral("displayname")).toString();
        m_pending = {{QStringLiteral("id"), id}, {QStringLiteral("server"), server},
                     {QStringLiteral("user"), user}, {QStringLiteral("name"), name.isEmpty() ? user : name}};
        m_pendingLogin = login;
        m_pendingPassword = password;
        m_secrets->save(id, QJsonDocument(QJsonObject{{QStringLiteral("login"), login},
                                                      {QStringLiteral("password"), password}})
                                .toJson(QJsonDocument::Compact));
    });
}

void Accounts::cancelLogin()
{
    ++m_attempt;
    m_pollTimer.stop();
    m_pollToken.clear();
    setLogin(QString());
}

void Accounts::use(const QString &id)
{
    if (id == m_current || find(m_list, id).isEmpty())
        return;
    m_current = id;
    store();
    setState(QStringLiteral("starting"));
    m_client->setAccount(QString(), QString(), QString(), QString(), QString());
    m_secrets->load(id);
}

void Accounts::reconnect()
{
    setState(QStringLiteral("starting"));
    m_client->setAccount(QString(), QString(), QString(), QString(), QString());
    start();
}

void Accounts::revoke(const QString &server, const QString &login, const QString &password)
{
    if (password.isEmpty())
        return;
    // Not through Client: the account is gone there, or never was the current one.
    QNetworkReply *reply = Http::manager()->deleteResource(
        authorized(server + QStringLiteral("/ocs/v2.php/core/apppassword"), login, password));
    Http::setTimeout(reply, 20000);
    connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
}

void Accounts::remove(const QString &id)
{
    const QVariantMap account = find(m_list, id);
    if (account.isEmpty())
        return;
    m_removed.insert(id, account.value(QStringLiteral("server")).toString());
    for (int i = m_list.size() - 1; i >= 0; --i) {
        if (m_list.at(i).toMap().value(QStringLiteral("id")) == id)
            m_list.removeAt(i);
    }
    if (id == m_current) {
        m_current = m_list.isEmpty() ? QString() : m_list.first().toMap().value(QStringLiteral("id")).toString();
        m_client->setAccount(QString(), QString(), QString(), QString(), QString());
        setState(QStringLiteral("starting"));
        store();
        start();
    } else {
        store();
    }
    m_settings->store().remove(QStringLiteral("autoupload-") + id);
    emit removed(id);
    FileModel::clearCache(id);
    ImageNetworkFactory::clearCache();
    m_secrets->load(id); // then the password is revoked and deleted
}
