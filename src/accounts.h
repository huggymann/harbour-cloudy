// SPDX-License-Identifier: GPL-3.0-only
// The accounts, logging in and switching between them (docs/decisions/0003-credentials.md).
#ifndef CLOUDY_ACCOUNTS_H
#define CLOUDY_ACCOUNTS_H

#include <functional>

#include <QMap>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

class Client;
class QNetworkReply;
class SecretStore;
class Settings;

class Accounts : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList list READ list NOTIFY changed) // {id, server, user, name}
    Q_PROPERTY(QString current READ current NOTIFY changed)
    // "starting", "none" (log in first), "ready", "locked" (the password could not be read)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    // Login: "", "connecting", "browser" (waiting for the user there), "saving"
    Q_PROPERTY(QString loginState READ loginState NOTIFY loginChanged)
    Q_PROPERTY(QString loginError READ loginError NOTIFY loginChanged)
    // The server's certificate, if that was the reason the login failed: {server, fingerprint,
    // name, issuer, until, changed}; changed: another one was accepted before.
    Q_PROPERTY(QVariantMap certificate READ certificate NOTIFY loginChanged)
public:
    Accounts(Client *client, Settings *settings, QObject *parent = nullptr);

    QVariantList list() const { return m_list; }
    QString current() const { return m_current; }
    QString state() const { return m_state; }
    QString loginState() const { return m_loginState; }
    QString loginError() const { return m_loginError; }

    QVariantMap certificate() const { return m_certificate; }

    Q_INVOKABLE void start();
    // From now on this certificate, and only this one, is good enough for that server.
    Q_INVOKABLE void trust(const QString &server, const QString &fingerprint);
    Q_INVOKABLE static bool isPlainHttp(const QString &address);
    // Opens the server's login page in the browser; emits loggedIn when done.
    Q_INVOKABLE void login(const QString &address);
    Q_INVOKABLE void loginWithPassword(const QString &address, const QString &user, const QString &password);
    Q_INVOKABLE void cancelLogin();
    Q_INVOKABLE void reconnect(); // the current account, from the beginning
    Q_INVOKABLE void use(const QString &id);
    // Revokes the app password on the server as well, if it can be reached, and deletes the cached
    // lists and previews. Downloaded files stay.
    Q_INVOKABLE void remove(const QString &id);

signals:
    void changed();
    void stateChanged();
    void loginChanged();
    void loggedIn();
    void removed(const QString &id);
    void openBrowser(const QUrl &url);
    // The current server has another certificate than the one the user trusted. Said once.
    void certificateChanged(const QVariantMap &certificate);

private:
    void findServer(const QUrl &url, int redirects, std::function<void(const QString &)> found);
    void poll();
    void verify(const QString &server, const QString &login, const QString &password);
    void setLogin(const QString &state, const QString &error = QString());
    void setState(const QString &state);
    void saveTrusted();
    QVariantMap describe(const QUrl &url) const; // the certificate that was refused there
    void store();
    void revoke(const QString &server, const QString &login, const QString &password);

    Client *m_client;
    Settings *m_settings;
    SecretStore *m_secrets;
    QVariantList m_list;
    QMap<QString, QString> m_removed; // id → server, until the app password is revoked
    QString m_current;
    QString m_state = QStringLiteral("starting");
    QString m_loginState, m_loginError;
    QVariantMap m_certificate;
    QByteArray m_asked; // the fingerprint certificateChanged was emitted for
    QMap<QString, QByteArray> m_trusted; // see Http::setTrusted
    int m_attempt = 0; // answers of an abandoned login are ignored
    QString m_server;
    QUrl m_pollUrl;
    QByteArray m_pollToken;
    QTimer m_pollTimer;
    QVariantMap m_pending; // the new account until its password is stored
    QString m_pendingPassword;
    QString m_pendingLogin;
};

#endif
