// SPDX-License-Identifier: GPL-3.0-only
// The connection to the current account's server: authenticated WebDAV and OCS requests, and the
// file operations. Credentials go only to URLs below the account's server address: redirects are
// not followed with them.
#ifndef CLOUDY_CLIENT_H
#define CLOUDY_CLIENT_H

#include <functional>

#include <QJSValue>
#include <QNetworkRequest>
#include <QObject>
#include <QQmlNetworkAccessManagerFactory>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

class QIODevice;
class QNetworkReply;

class Client : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY accountChanged)
    Q_PROPERTY(QString server READ server NOTIFY accountChanged)
    Q_PROPERTY(QString user READ user NOTIFY accountChanged)
    Q_PROPERTY(bool ownCertificate READ ownCertificate NOTIFY accountChanged)
    Q_PROPERTY(QVariantMap capabilities READ capabilities NOTIFY infoChanged)
    // The ids of the apps in the server's menu, e.g. "dashboard", "photos".
    Q_PROPERTY(QStringList apps READ apps NOTIFY infoChanged)
    Q_PROPERTY(QString serverVersion READ serverVersion NOTIFY infoChanged) // "35.0.4"
    Q_PROPERTY(QString color READ color NOTIFY infoChanged)
    Q_PROPERTY(QString displayName READ displayName NOTIFY infoChanged)
    Q_PROPERTY(double quotaUsed READ quotaUsed NOTIFY infoChanged)
    Q_PROPERTY(double quotaTotal READ quotaTotal NOTIFY infoChanged) // <= 0: no limit
public:
    using Done = std::function<void(QNetworkReply *)>;

    explicit Client(QObject *parent = nullptr);

    QString accountId() const { return m_accountId; }
    bool ready() const { return !m_password.isEmpty(); }
    // The server refused the login: nothing should be sent unasked until there is a new one, or
    // the server slows down or blocks the phone.
    bool rejected() const { return m_rejected; }
    void reject();
    QString server() const { return m_server; }
    // The user accepted the server's certificate themselves; the media player can't be told.
    bool ownCertificate() const;
    QString user() const { return m_user; }
    QVariantMap capabilities() const { return m_capabilities; }
    QStringList apps() const { return m_apps; }
    QString serverVersion() const { return m_serverVersion; }
    QString color() const { return m_color; }
    QString displayName() const { return m_displayName.isEmpty() ? m_user : m_displayName; }
    double quotaUsed() const { return m_quotaUsed; }
    double quotaTotal() const { return m_quotaTotal; }

    // An empty id means nobody is logged in.
    void setAccount(const QString &id, const QString &server, const QString &user,
                    const QString &login, const QString &password);

    QString filesRoot() const { return QStringLiteral("/remote.php/dav/files/") + m_user; }
    QString trashRoot() const { return QStringLiteral("/remote.php/dav/trashbin/") + m_user + QStringLiteral("/trash"); }
    QString photosRoot() const { return QStringLiteral("/remote.php/dav/photos/") + m_user; }
    QString teamRoot() const { return QStringLiteral("/remote.php/dav/groupfolders/") + m_user; }
    QUrl davUrl(const QString &decodedPath) const; // e.g. filesRoot() + entry.path
    QNetworkRequest request(const QUrl &url) const;
    // Calls done when finished unless `context` or the account is gone by then.
    QNetworkReply *send(const QByteArray &verb, const QNetworkRequest &request, const QByteArray &body,
                        QObject *context, Done done);
    // The folder and those above it, as far as they are missing.
    void makeFolder(const QString &path, QObject *context, std::function<void(bool)> done, bool again = false);
    static int status(QNetworkReply *reply);
    static bool ok(QNetworkReply *reply);
    static QString errorText(QNetworkReply *reply); // for people; empty when ok

    // From QML: callback(error, data); error is "" on success. Dropped if `page` is destroyed.
    Q_INVOKABLE void ocs(QObject *page, const QString &method, const QString &path,
                         const QVariantMap &params, const QJSValue &callback);
    Q_INVOKABLE void createFolder(QObject *page, const QString &path, const QJSValue &callback);
    Q_INVOKABLE void createFile(QObject *page, const QString &path, const QString &text, const QJSValue &callback);
    Q_INVOKABLE void remove(QObject *page, const QString &path, const QJSValue &callback);
    // Fails instead of replacing something that is already there.
    Q_INVOKABLE void move(QObject *page, const QString &from, const QString &to, const QJSValue &callback);
    Q_INVOKABLE void copy(QObject *page, const QString &from, const QString &to, const QJSValue &callback);
    Q_INVOKABLE void setFavorite(QObject *page, const QString &path, bool on, const QJSValue &callback);
    // Trash: `path` as in the trash listing. An empty path empties the trash.
    Q_INVOKABLE void restore(QObject *page, const QString &path, const QString &originalPath, const QJSValue &callback);
    Q_INVOKABLE void removeFromTrash(QObject *page, const QString &path, const QJSValue &callback);
    // The entry of one path, as in a listing.
    Q_INVOKABLE void stat(QObject *page, const QString &path, const QJSValue &callback);
    // The entry of the file with this id, wherever it is; null if there is none.
    Q_INVOKABLE void find(QObject *page, const QString &fileId, const QJSValue &callback);
    // Albums refer to files; none of these operations changes a file. callback(error, [{path, name,
    // count, photo, own}]); `path` as FileModel's "album" view wants it, `photo` a file id or "".
    Q_INVOKABLE void albums(QObject *page, const QJSValue &callback);
    Q_INVOKABLE void createAlbum(QObject *page, const QString &name, const QJSValue &callback);
    Q_INVOKABLE void renameAlbum(QObject *page, const QString &path, const QString &name, const QJSValue &callback);
    // An album ("/albums/Name") or a photo's place in one ("/albums/Name/12-a.jpg").
    Q_INVOKABLE void removeFromAlbums(QObject *page, const QString &path, const QJSValue &callback);
    // A photo that is already in the album is no error.
    Q_INVOKABLE void addToAlbum(QObject *page, const QString &filePath, const QString &album, const QJSValue &callback);
    // Text files up to 1 MB: callback(error, {text, editable, crlf, etag}). Line endings of Windows
    // (crlf) are removed for the editor and put back by saveText, which replaces only the version
    // with this ETag.
    Q_INVOKABLE void loadText(QObject *page, const QString &path, const QJSValue &callback);
    Q_INVOKABLE void saveText(QObject *page, const QString &path, const QString &etag, const QString &text,
                              bool crlf, const QJSValue &callback);
    static QVariantMap readText(const QByteArray &data);
    // callback(error, [{text, author, user, date}])
    Q_INVOKABLE void comments(QObject *page, const QString &fileId, const QJSValue &callback);
    Q_INVOKABLE void addComment(QObject *page, const QString &fileId, const QString &text, const QJSValue &callback);
    // callback(error, [{id, date, size}]), newest first
    Q_INVOKABLE void versions(QObject *page, const QString &fileId, const QJSValue &callback);
    Q_INVOKABLE void restoreVersion(QObject *page, const QString &fileId, const QString &version,
                                    const QString &path, const QJSValue &callback);
    // Locks for others (files_lock); needs capabilities.files.locking.
    Q_INVOKABLE void setLocked(QObject *page, const QString &path, bool on, const QJSValue &callback);
    Q_INVOKABLE QString previewUrl(const QString &fileId, const QString &etag, int size, bool crop) const;
    Q_INVOKABLE QString avatarUrl(const QString &user, int size) const;
    void refreshInfo();
    void completeInfo(); // asks again if the server could not be reached

    int infoPause = 30000; // ms until then, if nothing else tells that the server is back

signals:
    void accountChanged();
    void infoChanged();
    void folderChanged(const QString &path); // its listing is out of date
    void reached();                          // the server answered as it should
    void handshakeFailed(const QUrl &url);   // the server's certificate was not accepted
    void unauthorized();                     // the app password was revoked

private:
    void simple(const QByteArray &verb, const QNetworkRequest &request, const QByteArray &body,
                QObject *page, const QStringList &folders, const QJSValue &callback);
    void transfer(const QByteArray &verb, QObject *page, const QString &from, const QString &to,
                  const QJSValue &callback);

    QString m_accountId, m_server, m_user, m_displayName, m_color, m_serverVersion;
    QByteArray m_password; // the Authorization header
    bool m_rejected = false;
    bool m_infoMissing = false;
    QTimer m_infoLater;
    QVariantMap m_capabilities;
    QStringList m_apps;
    double m_quotaUsed = 0;
    double m_quotaTotal = 0;
};

// Lets QML's Image load previews and avatars: adds the credentials for the account's server only.
class ImageNetworkFactory : public QQmlNetworkAccessManagerFactory
{
public:
    QNetworkAccessManager *create(QObject *parent) override;
    // Talk's pictures give sizes in percent, which Qt 5.6 reads as plain numbers.
    static QByteArray withoutPercent(const QByteArray &svg);
    static void setCredentials(const QString &server, const QByteArray &authorization);
    static void clearCache(); // of all accounts: they share it
};

#endif
