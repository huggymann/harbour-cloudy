// SPDX-License-Identifier: GPL-3.0-only
#include "client.h"

#include <algorithm>
#include <cstring>

#include <QBuffer>
#include <QDirIterator>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QMutex>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QPointer>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrlQuery>

#include "davparser.h"
#include "http.h"

namespace {

const QString DefaultColor = QStringLiteral("#0082c9");

QMutex imageMutex;
QByteArray imageServer; // with a trailing slash
QByteArray imageAuthorization;

// An answer that is changed before QML's Image gets it.
class SvgReply : public QNetworkReply
{
public:
    SvgReply(QNetworkReply *answer, QObject *parent)
        : QNetworkReply(parent), m_answer(answer)
    {
        // Both stay children of the manager: it deletes each reply it finds, also one inside another.
        setRequest(answer->request());
        setUrl(answer->url());
        setOperation(answer->operation());
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        connect(answer, &QNetworkReply::finished, this, [this]() {
            m_data = ImageNetworkFactory::withoutPercent(m_answer->readAll());
            for (const auto a : {QNetworkRequest::HttpStatusCodeAttribute, QNetworkRequest::RedirectionTargetAttribute})
                setAttribute(a, m_answer->attribute(a));
            if (m_answer->error() != NoError)
                setError(m_answer->error(), m_answer->errorString());
            m_answer->deleteLater();
            setFinished(true);
            emit finished();
        });
    }
    ~SvgReply() override
    {
        if (m_answer)
            m_answer->deleteLater();
    }
    void abort() override
    {
        if (m_answer)
            m_answer->abort();
    }
    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override { return m_data.size() - m_read + QIODevice::bytesAvailable(); }

protected:
    qint64 readData(char *to, qint64 max) override
    {
        const int n = int(qMin(max, qint64(m_data.size() - m_read)));
        memcpy(to, m_data.constData() + m_read, size_t(n));
        m_read += n;
        return n;
    }

private:
    QPointer<QNetworkReply> m_answer;
    QByteArray m_data;
    int m_read = 0;
};

class ImageNetwork : public QNetworkAccessManager
{
public:
    using QNetworkAccessManager::QNetworkAccessManager;

protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &original, QIODevice *data) override
    {
        setNetworkAccessible(Accessible); // see Http::manager()
        QNetworkRequest r(original);
        r.setRawHeader("User-Agent", Http::userAgent().toUtf8());
        bool talk = false;
        QMutexLocker lock(&imageMutex);
        if (!imageServer.isEmpty() && r.url().toEncoded().startsWith(imageServer)) {
            r.setRawHeader("Authorization", imageAuthorization);
            r.setRawHeader("OCS-APIRequest", "true");
            r.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
            r.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
            r.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
            talk = r.url().path().contains(QLatin1String("/apps/spreed/"));
        }
        QNetworkReply *reply = QNetworkAccessManager::createRequest(op, r, data);
        return talk ? new SvgReply(reply, this) : reply;
    }
};

void callBack(QJSValue callback, const QString &error, const QVariant &data)
{
    if (!callback.isCallable())
        return;
    QJSValueList args{QJSValue(error)};
    if (QJSEngine *engine = callback.engine())
        args << engine->toScriptValue(data);
    const QJSValue result = callback.call(args);
    if (result.isError())
        qWarning("cloudy: callback: %s", qPrintable(result.toString()));
}

QString previewDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/previews");
}

} // namespace

QNetworkAccessManager *ImageNetworkFactory::create(QObject *parent)
{
    auto *nam = new ImageNetwork(parent);
    Http::checkCertificates(nam);
    auto *cache = new QNetworkDiskCache(nam);
    cache->setCacheDirectory(previewDir());
    cache->setMaximumCacheSize(200 * 1024 * 1024);
    nam->setCache(cache);
    return nam;
}

QByteArray ImageNetworkFactory::withoutPercent(const QByteArray &svg)
{
    if (!svg.left(1000).contains("<svg"))
        return svg; // a photo
    QString text = QString::fromUtf8(svg);
    const int size = QRegularExpression(QStringLiteral("<svg[^>]*\\swidth=\"(\\d+)\"")).match(text).captured(1).toInt();
    const QRegularExpression percent(QStringLiteral("=\"(\\d+)%\""));
    for (auto m = percent.match(text); size && m.hasMatch(); m = percent.match(text))
        text.replace(m.capturedStart(), m.capturedLength(), QStringLiteral("=\"%1\"").arg(m.captured(1).toInt() * size / 100));
    return text.toUtf8();
}

void ImageNetworkFactory::setCredentials(const QString &server, const QByteArray &authorization)
{
    QMutexLocker lock(&imageMutex);
    imageServer = server.isEmpty() ? QByteArray() : QUrl(server + QLatin1Char('/')).toEncoded();
    imageAuthorization = authorization;
}

void ImageNetworkFactory::clearCache()
{
    // Only the files: a QNetworkDiskCache in use expects its folders to stay.
    QDirIterator it(previewDir(), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext())
        QFile::remove(it.next());
}

Client::Client(QObject *parent)
    : QObject(parent)
    , m_color(DefaultColor)
{
    m_infoLater.setSingleShot(true);
    connect(&m_infoLater, &QTimer::timeout, this, &Client::completeInfo);
}

void Client::setAccount(const QString &id, const QString &server, const QString &user,
                        const QString &login, const QString &password)
{
    m_accountId = id;
    m_server = server;
    m_user = user;
    m_password = password.isEmpty()
        ? QByteArray() : "Basic " + (login + QLatin1Char(':') + password).toUtf8().toBase64();
    m_displayName.clear();
    m_color = DefaultColor;
    m_capabilities.clear();
    m_serverVersion.clear();
    m_apps.clear();
    m_quotaUsed = m_quotaTotal = 0;
    ImageNetworkFactory::setCredentials(server, m_password);
    m_rejected = false;
    m_infoMissing = false;
    m_infoLater.stop();
    emit accountChanged();
    emit infoChanged();
    if (ready())
        refreshInfo();
}

bool Client::ownCertificate() const
{
    return m_server.startsWith(QLatin1String("https:")) && !Http::trusted(Http::serverKey(QUrl(m_server))).isEmpty();
}

QUrl Client::davUrl(const QString &decodedPath) const
{
    return QUrl::fromEncoded(QUrl(m_server).toEncoded() + Dav::encodePath(decodedPath), QUrl::StrictMode);
}

QNetworkRequest Client::request(const QUrl &url) const
{
    QNetworkRequest r(url);
    r.setRawHeader("User-Agent", Http::userAgent().toUtf8());
    r.setRawHeader("Authorization", m_password);
    r.setRawHeader("OCS-APIRequest", "true"); // tells Nextcloud this is no browser (CSRF check)
    // No session cookies: they would mix up two accounts on one server.
    r.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    r.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    return r;
}

QNetworkReply *Client::send(const QByteArray &verb, const QNetworkRequest &request, const QByteArray &body,
                            QObject *context, Done done)
{
    QNetworkRequest r(request);
    QBuffer *buffer = nullptr;
    if (!body.isEmpty()) {
        if (!r.hasRawHeader("Content-Type"))
            r.setRawHeader("Content-Type", "application/xml; charset=utf-8");
        buffer = new QBuffer;
        buffer->setData(body);
        buffer->open(QIODevice::ReadOnly);
    }
    QNetworkReply *reply = Http::manager()->sendCustomRequest(r, verb, buffer);
    if (buffer)
        buffer->setParent(reply);
    Http::setTimeout(reply, 60000);
    const QPointer<QObject> guard(context ? context : this);
    const QString account = m_accountId;
    connect(reply, &QNetworkReply::finished, this, [this, reply, guard, account, done]() {
        reply->deleteLater();
        if (account != m_accountId)
            return;
        if (status(reply) == 401)
            reject();
        else if (ok(reply))
            emit reached();
        else if (reply->error() == QNetworkReply::SslHandshakeFailedError)
            emit handshakeFailed(reply->url());
        if (guard)
            done(reply);
    });
    return reply;
}

void Client::reject()
{
    m_rejected = true;
    emit unauthorized();
}

int Client::status(QNetworkReply *reply)
{
    return reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
}

bool Client::ok(QNetworkReply *reply)
{
    const int code = status(reply);
    return reply->error() == QNetworkReply::NoError && code >= 200 && code < 300;
}

QString Client::errorText(QNetworkReply *reply)
{
    if (ok(reply))
        return QString();
    const int code = status(reply);
    switch (code >= 200 && code < 300 ? 0 : code) { // a good answer that broke off: no connection
    case 0:
        break;
    case 401:
        //% "The server no longer accepts this login"
        return qtTrId("cloudy-err-login");
    case 403:
        //% "You are not allowed to do that"
        return qtTrId("cloudy-err-forbidden");
    case 404:
        //% "Not found on the server"
        return qtTrId("cloudy-err-notfound");
    case 405:
    case 412:
        //% "Already there, or changed on the server"
        return qtTrId("cloudy-err-exists");
    case 423:
        //% "The file is locked"
        return qtTrId("cloudy-err-locked");
    case 429:
        //% "Too many attempts. Please wait a moment"
        return qtTrId("cloudy-err-throttled");
    case 503:
        //% "The server is in maintenance mode"
        return qtTrId("cloudy-err-maintenance");
    case 507:
        //% "There is no space left on the server"
        return qtTrId("cloudy-err-quota");
    default:
        //% "The server answered with error %1"
        return qtTrId("cloudy-err-status").arg(code);
    }
    if (reply->error() == QNetworkReply::SslHandshakeFailedError) {
        //% "The server's certificate is not trusted"
        return qtTrId("cloudy-err-certificate");
    }
    //% "The server can't be reached"
    return qtTrId("cloudy-err-network");
}

void Client::ocs(QObject *page, const QString &method, const QString &path, const QVariantMap &params,
                 const QJSValue &callback)
{
    QUrl url = davUrl(QStringLiteral("/ocs/v2.php/") + path);
    QByteArray form;
    for (auto it = params.constBegin(); it != params.constEnd(); ++it) {
        form += (form.isEmpty() ? "" : "&") + QUrl::toPercentEncoding(it.key()) + '='
            + QUrl::toPercentEncoding(it.value().toString());
    }
    const bool inUrl = method == QLatin1String("GET") || method == QLatin1String("DELETE");
    url.setQuery(QString::fromLatin1("format=json" + (inUrl && !form.isEmpty() ? '&' + form : QByteArray())),
                 QUrl::StrictMode);
    QNetworkRequest r = request(url);
    if (!inUrl)
        r.setRawHeader("Content-Type", "application/x-www-form-urlencoded");
    send(method.toLatin1(), r, inUrl ? QByteArray() : form, page, [callback](QNetworkReply *reply) {
        const QJsonObject answer = QJsonDocument::fromJson(reply->readAll()).object()
                                       .value(QStringLiteral("ocs")).toObject();
        QString error = errorText(reply);
        // The server's own words say more, e.g. which password rule was broken.
        const QString message = answer.value(QStringLiteral("meta")).toObject()
                                    .value(QStringLiteral("message")).toString();
        if (!error.isEmpty() && status(reply) != 401 && !message.isEmpty())
            error = message;
        callBack(callback, error, answer.value(QStringLiteral("data")).toVariant());
    });
}

void Client::simple(const QByteArray &verb, const QNetworkRequest &request, const QByteArray &body,
                    QObject *page, const QStringList &folders, const QJSValue &callback)
{
    // Lists are refreshed even when the page that asked is gone.
    const QPointer<QObject> guard(page);
    send(verb, request, body, this, [this, guard, folders, callback](QNetworkReply *reply) {
        if (ok(reply)) {
            for (const QString &folder : folders)
                emit folderChanged(folder);
        }
        if (guard)
            callBack(callback, errorText(reply), QVariant());
    });
}

void Client::createFolder(QObject *page, const QString &path, const QJSValue &callback)
{
    simple("MKCOL", request(davUrl(filesRoot() + path)), QByteArray(), page, {Dav::parentPath(path)}, callback);
}

void Client::makeFolder(const QString &path, QObject *context, std::function<void(bool)> done, bool again)
{
    if (path.size() < 2) {
        done(true);
        return;
    }
    send("MKCOL", request(davUrl(filesRoot() + path)), QByteArray(), context,
         [this, path, context, done, again](QNetworkReply *reply) {
        if (ok(reply))
            emit folderChanged(Dav::parentPath(path));
        if (ok(reply) || status(reply) == 405) { // 405: it is there
            done(true);
        } else if (status(reply) == 409 && !again) { // the one above is missing
            makeFolder(Dav::parentPath(path), context, [this, path, context, done](bool made) {
                if (made)
                    makeFolder(path, context, done, true);
                else
                    done(false);
            });
        } else {
            done(false);
        }
    });
}

void Client::createFile(QObject *page, const QString &path, const QString &text, const QJSValue &callback)
{
    QNetworkRequest r = request(davUrl(filesRoot() + path));
    r.setRawHeader("If-None-Match", "*"); // never replaces a file
    r.setRawHeader("Content-Type", "text/plain; charset=utf-8");
    simple("PUT", r, text.toUtf8(), page, {Dav::parentPath(path)}, callback);
}

void Client::remove(QObject *page, const QString &path, const QJSValue &callback)
{
    if (path.size() < 2) // never the root
        return;
    simple("DELETE", request(davUrl(filesRoot() + path)), QByteArray(), page, {Dav::parentPath(path)}, callback);
}

void Client::transfer(const QByteArray &verb, QObject *page, const QString &from, const QString &to,
                      const QJSValue &callback)
{
    QNetworkRequest r = request(davUrl(filesRoot() + from));
    r.setRawHeader("Destination", davUrl(filesRoot() + to).toEncoded());
    r.setRawHeader("Overwrite", "F");
    QStringList folders{Dav::parentPath(from), Dav::parentPath(to)};
    folders.removeDuplicates();
    simple(verb, r, QByteArray(), page, folders, callback);
}

void Client::move(QObject *page, const QString &from, const QString &to, const QJSValue &callback)
{
    transfer("MOVE", page, from, to, callback);
}

void Client::copy(QObject *page, const QString &from, const QString &to, const QJSValue &callback)
{
    transfer("COPY", page, from, to, callback);
}

void Client::setFavorite(QObject *page, const QString &path, bool on, const QJSValue &callback)
{
    const QByteArray body = QByteArray("<?xml version=\"1.0\"?><d:propertyupdate xmlns:d=\"DAV:\" "
                                       "xmlns:oc=\"http://owncloud.org/ns\"><d:set><d:prop><oc:favorite>")
        + (on ? "1" : "0") + "</oc:favorite></d:prop></d:set></d:propertyupdate>";
    simple("PROPPATCH", request(davUrl(filesRoot() + path)), body, page, {Dav::parentPath(path)}, callback);
}

void Client::restore(QObject *page, const QString &path, const QString &originalPath, const QJSValue &callback)
{
    QNetworkRequest r = request(davUrl(trashRoot() + path));
    r.setRawHeader("Destination", davUrl(QStringLiteral("/remote.php/dav/trashbin/") + m_user
                                         + QStringLiteral("/restore") + path).toEncoded());
    simple("MOVE", r, QByteArray(), page,
           // The root: where it goes if its folder is gone.
           {QStringLiteral("trash"), Dav::parentPath(originalPath), QStringLiteral("/")}, callback);
}

void Client::removeFromTrash(QObject *page, const QString &path, const QJSValue &callback)
{
    simple("DELETE", request(davUrl(trashRoot() + path)), QByteArray(), page, {QStringLiteral("trash")}, callback);
}

void Client::stat(QObject *page, const QString &path, const QJSValue &callback)
{
    QNetworkRequest r = request(davUrl(filesRoot() + path));
    r.setRawHeader("Depth", "0");
    send("PROPFIND", r, Dav::propfindBody(), page, [this, callback](QNetworkReply *reply) {
        const QList<FileEntry> list = Dav::parse(reply->readAll(), filesRoot());
        callBack(callback, errorText(reply), list.isEmpty() ? QVariant() : QVariant(list.first().toMap()));
    });
}

void Client::find(QObject *page, const QString &fileId, const QJSValue &callback)
{
    QNetworkRequest r = request(davUrl(QStringLiteral("/remote.php/dav/")));
    r.setRawHeader("Content-Type", "text/xml; charset=utf-8");
    send("SEARCH", r, Dav::searchBody(m_user, QStringLiteral("id"), fileId, 1), page, [this, callback](QNetworkReply *reply) {
        const QList<FileEntry> list = Dav::parse(reply->readAll(), filesRoot());
        callBack(callback, errorText(reply), list.isEmpty() ? QVariant() : QVariant(list.first().toMap()));
    });
}

void Client::albums(QObject *page, const QJSValue &callback)
{
    const auto read = [this](QNetworkReply *reply, const QString &folder) {
        QVariantList list;
        const QString root = photosRoot() + folder;
        for (const QVariant &v : Dav::parseProps(reply->readAll())) {
            const QVariantMap m = v.toMap();
            QString path = m.value(QStringLiteral("href")).toString();
            while (path.endsWith(QLatin1Char('/')))
                path.chop(1);
            const int at = path.indexOf(root + QLatin1Char('/'));
            if (at < 0)
                continue; // the list itself
            const QString name = path.mid(at + root.size() + 1);
            const QString photo = m.value(QStringLiteral("last-photo")).toString();
            list.append(QVariantMap{{QStringLiteral("path"), folder + QLatin1Char('/') + name},
                                    {QStringLiteral("name"), name},
                                    {QStringLiteral("count"), m.value(QStringLiteral("nbItems")).toInt()},
                                    {QStringLiteral("photo"), photo.toLongLong() > 0 ? photo : QString()},
                                    {QStringLiteral("own"), folder == QLatin1String("/albums")}});
        }
        return list;
    };
    const auto ask = [this, page](const QString &folder, Done done) {
        QNetworkRequest r = request(davUrl(photosRoot() + folder + QLatin1Char('/')));
        r.setRawHeader("Depth", "1");
        send("PROPFIND", r, Dav::albumsBody(), page, done);
    };
    ask(QStringLiteral("/albums"), [read, ask, callback](QNetworkReply *own) {
        const QString error = errorText(own);
        const QVariantList list = read(own, QStringLiteral("/albums"));
        if (!error.isEmpty())
            return callBack(callback, error, list);
        ask(QStringLiteral("/sharedalbums"), [read, list, callback](QNetworkReply *shared) {
            // Own albums are shown even if the server knows no shared ones.
            callBack(callback, QString(), ok(shared) ? list + read(shared, QStringLiteral("/sharedalbums")) : list);
        });
    });
}

void Client::createAlbum(QObject *page, const QString &name, const QJSValue &callback)
{
    simple("MKCOL", request(davUrl(photosRoot() + QStringLiteral("/albums/") + name)), QByteArray(), page,
           {QStringLiteral("/albums")}, callback);
}

void Client::renameAlbum(QObject *page, const QString &path, const QString &name, const QJSValue &callback)
{
    QNetworkRequest r = request(davUrl(photosRoot() + path));
    r.setRawHeader("Destination", davUrl(photosRoot() + QStringLiteral("/albums/") + name).toEncoded());
    r.setRawHeader("Overwrite", "F");
    simple("MOVE", r, QByteArray(), page, {QStringLiteral("/albums")}, callback);
}

void Client::removeFromAlbums(QObject *page, const QString &path, const QJSValue &callback)
{
    if (!path.startsWith(QLatin1String("/albums/")) || path.size() < 9)
        return;
    simple("DELETE", request(davUrl(photosRoot() + path)), QByteArray(), page, {Dav::parentPath(path)}, callback);
}

void Client::addToAlbum(QObject *page, const QString &filePath, const QString &album, const QJSValue &callback)
{
    QNetworkRequest r = request(davUrl(filesRoot() + filePath));
    r.setRawHeader("Destination", davUrl(photosRoot() + album + filePath.mid(filePath.lastIndexOf(QLatin1Char('/'))))
                                      .toEncoded());
    r.setRawHeader("Overwrite", "F");
    const QPointer<QObject> guard(page);
    send("COPY", r, QByteArray(), this, [this, guard, album, callback](QNetworkReply *reply) {
        const bool there = status(reply) == 409;
        if (ok(reply))
            emit folderChanged(album);
        if (guard)
            callBack(callback, there ? QString() : errorText(reply), QVariant());
    });
}

QVariantMap Client::readText(const QByteArray &data)
{
    QString text = QString::fromUtf8(data);
    // Saving would destroy anything that isn't UTF-8.
    const bool editable = text.toUtf8() == data;
    const int lines = text.count(QLatin1Char('\n'));
    // Only if every line ends that way, or saving could not bring it back.
    const bool crlf = lines > 0 && text.count(QLatin1String("\r\n")) == lines && text.count(QLatin1Char('\r')) == lines;
    if (crlf)
        text.remove(QLatin1Char('\r'));
    return {{QStringLiteral("text"), text}, {QStringLiteral("editable"), editable}, {QStringLiteral("crlf"), crlf}};
}

void Client::loadText(QObject *page, const QString &path, const QJSValue &callback)
{
    send("GET", request(davUrl(filesRoot() + path)), QByteArray(), page, [callback](QNetworkReply *reply) {
        QVariantMap data = readText(reply->readAll());
        data.insert(QStringLiteral("etag"), QString::fromLatin1(reply->rawHeader("ETag")));
        callBack(callback, errorText(reply), data);
    });
}

void Client::saveText(QObject *page, const QString &path, const QString &etag, const QString &text,
                      bool crlf, const QJSValue &callback)
{
    QString content = text;
    if (crlf)
        content.replace(QLatin1Char('\n'), QLatin1String("\r\n"));
    QNetworkRequest r = request(davUrl(filesRoot() + path));
    r.setRawHeader("If-Match", etag.toUtf8());
    r.setRawHeader("Content-Type", "application/octet-stream");
    const QPointer<QObject> guard(page);
    send("PUT", r, content.toUtf8(), this, [this, guard, path, callback](QNetworkReply *reply) {
        if (ok(reply))
            emit folderChanged(Dav::parentPath(path));
        if (guard)
            callBack(callback, errorText(reply), QString::fromLatin1(reply->rawHeader("ETag")));
    });
}

void Client::comments(QObject *page, const QString &fileId, const QJSValue &callback)
{
    const QByteArray body = "<?xml version=\"1.0\"?><oc:filter-comments xmlns:oc=\"http://owncloud.org/ns\">"
                            "<oc:limit>100</oc:limit><oc:offset>0</oc:offset></oc:filter-comments>";
    send("REPORT", request(davUrl(QStringLiteral("/remote.php/dav/comments/files/") + fileId)), body, page,
         [callback](QNetworkReply *reply) {
        QVariantList list;
        for (const QVariant &v : Dav::parseProps(reply->readAll())) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("verb")).toString() != QLatin1String("comment"))
                continue;
            QDateTime date = QDateTime::fromString(m.value(QStringLiteral("creationDateTime")).toString().trimmed(),
                                                   Qt::RFC2822Date);
            if (!date.isValid()) {
                date = QLocale::c().toDateTime(m.value(QStringLiteral("creationDateTime")).toString(),
                                               QStringLiteral("ddd, dd MMM yyyy hh:mm:ss 'GMT'"));
                date.setTimeSpec(Qt::UTC);
            }
            list.append(QVariantMap{{QStringLiteral("text"), m.value(QStringLiteral("message"))},
                                    {QStringLiteral("author"), m.value(QStringLiteral("actorDisplayName"))},
                                    {QStringLiteral("user"), m.value(QStringLiteral("actorId"))},
                                    {QStringLiteral("date"), date}});
        }
        callBack(callback, errorText(reply), list);
    });
}

void Client::addComment(QObject *page, const QString &fileId, const QString &text, const QJSValue &callback)
{
    QNetworkRequest r = request(davUrl(QStringLiteral("/remote.php/dav/comments/files/") + fileId));
    r.setRawHeader("Content-Type", "application/json");
    const QJsonObject body{{QStringLiteral("actorType"), QStringLiteral("users")},
                           {QStringLiteral("verb"), QStringLiteral("comment")}, {QStringLiteral("message"), text}};
    simple("POST", r, QJsonDocument(body).toJson(QJsonDocument::Compact), page, {}, callback);
}

void Client::versions(QObject *page, const QString &fileId, const QJSValue &callback)
{
    const QByteArray body = "<?xml version=\"1.0\"?><d:propfind xmlns:d=\"DAV:\"><d:prop><d:getcontentlength/>"
                            "<d:getlastmodified/></d:prop></d:propfind>";
    QNetworkRequest r = request(davUrl(QStringLiteral("/remote.php/dav/versions/") + m_user
                                       + QStringLiteral("/versions/") + fileId));
    r.setRawHeader("Depth", "1");
    send("PROPFIND", r, body, page, [callback](QNetworkReply *reply) {
        QVariantList list;
        for (const QVariant &v : Dav::parseProps(reply->readAll())) {
            const QVariantMap m = v.toMap();
            const QString href = m.value(QStringLiteral("href")).toString();
            const QString id = href.mid(href.lastIndexOf(QLatin1Char('/')) + 1); // when it was made
            bool ok = false;
            const qint64 seconds = id.toLongLong(&ok);
            if (!ok || !m.contains(QStringLiteral("getcontentlength")))
                continue; // the folder itself
            list.prepend(QVariantMap{{QStringLiteral("id"), id},
                                     {QStringLiteral("date"), QDateTime::fromMSecsSinceEpoch(seconds * 1000)},
                                     {QStringLiteral("size"), m.value(QStringLiteral("getcontentlength")).toLongLong()}});
        }
        std::sort(list.begin(), list.end(), [](const QVariant &a, const QVariant &b) {
            return a.toMap().value(QStringLiteral("date")).toDateTime() > b.toMap().value(QStringLiteral("date")).toDateTime();
        });
        callBack(callback, errorText(reply), list);
    });
}

void Client::restoreVersion(QObject *page, const QString &fileId, const QString &version, const QString &path,
                            const QJSValue &callback)
{
    const QString root = QStringLiteral("/remote.php/dav/versions/") + m_user;
    QNetworkRequest r = request(davUrl(root + QStringLiteral("/versions/") + fileId + QLatin1Char('/') + version));
    r.setRawHeader("Destination", davUrl(root + QStringLiteral("/restore/target")).toEncoded());
    simple("MOVE", r, QByteArray(), page, {Dav::parentPath(path)}, callback);
}

void Client::setLocked(QObject *page, const QString &path, bool on, const QJSValue &callback)
{
    QNetworkRequest r = request(davUrl(filesRoot() + path));
    r.setRawHeader("X-User-Lock", "1");
    simple(on ? "LOCK" : "UNLOCK", r, QByteArray(), page, {Dav::parentPath(path)}, callback);
}

QString Client::previewUrl(const QString &fileId, const QString &etag, int size, bool crop) const
{
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("fileId"), fileId);
    q.addQueryItem(QStringLiteral("x"), QString::number(size));
    q.addQueryItem(QStringLiteral("y"), QString::number(size));
    q.addQueryItem(QStringLiteral("a"), crop ? QStringLiteral("0") : QStringLiteral("1"));
    q.addQueryItem(QStringLiteral("forceIcon"), QStringLiteral("0"));
    // Not read by the server: a changed file or another account must miss the cache.
    q.addQueryItem(QStringLiteral("c"), QString(etag).remove(QLatin1Char('"')) + m_accountId);
    return m_server + QStringLiteral("/index.php/core/preview?") + q.toString(QUrl::FullyEncoded);
}

QString Client::avatarUrl(const QString &user, int size) const
{
    return m_server + QStringLiteral("/index.php/avatar/%1/%2")
        .arg(QString::fromLatin1(QUrl::toPercentEncoding(user)), QString::number(size));
}

void Client::completeInfo()
{
    if (m_infoMissing && ready() && !m_rejected)
        refreshInfo();
}

void Client::refreshInfo()
{
    m_infoMissing = false;
    m_infoLater.stop();
    // Without the answers most functions stay hidden.
    const auto missing = [this](QNetworkReply *reply) {
        if (ok(reply))
            return false;
        if (status(reply) < 400 || status(reply) >= 500) {
            m_infoMissing = true;
            m_infoLater.start(infoPause);
        }
        return true;
    };
    const auto get = [this, missing](const QString &path, std::function<void(const QJsonObject &)> use) {
        QUrl url = davUrl(QStringLiteral("/ocs/v2.php/cloud/") + path);
        url.setQuery(QStringLiteral("format=json"));
        send("GET", request(url), QByteArray(), this, [this, use, missing](QNetworkReply *reply) {
            if (missing(reply))
                return;
            use(QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("ocs")).toObject()
                    .value(QStringLiteral("data")).toObject());
            emit infoChanged();
        });
    };
    get(QStringLiteral("capabilities"), [this](const QJsonObject &data) {
        const QJsonObject caps = data.value(QStringLiteral("capabilities")).toObject();
        m_capabilities = caps.toVariantMap();
        m_serverVersion = data.value(QStringLiteral("version")).toObject().value(QStringLiteral("string")).toString();
        const QString color = caps.value(QStringLiteral("theming")).toObject().value(QStringLiteral("color")).toString();
        if (QRegExp(QStringLiteral("#[0-9a-fA-F]{6}")).exactMatch(color))
            m_color = color;
    });
    QUrl url = davUrl(QStringLiteral("/ocs/v2.php/core/navigation/apps"));
    url.setQuery(QStringLiteral("format=json"));
    send("GET", request(url), QByteArray(), this, [this, missing](QNetworkReply *reply) {
        if (missing(reply))
            return;
        m_apps.clear();
        for (const QJsonValue &app : QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("ocs"))
                                         .toObject().value(QStringLiteral("data")).toArray())
            m_apps.append(app.toObject().value(QStringLiteral("id")).toString());
        emit infoChanged();
    });
    get(QStringLiteral("user"), [this](const QJsonObject &data) {
        m_displayName = data.value(QStringLiteral("displayname")).toString();
        if (m_displayName.isEmpty())
            m_displayName = data.value(QStringLiteral("display-name")).toString();
        const QJsonObject quota = data.value(QStringLiteral("quota")).toObject();
        m_quotaUsed = quota.value(QStringLiteral("used")).toDouble();
        m_quotaTotal = quota.value(QStringLiteral("quota")).toDouble();
    });
}
