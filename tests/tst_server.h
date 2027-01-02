// SPDX-License-Identifier: GPL-3.0-only
// Transfers and file operations against a real Nextcloud (a throwaway one: scripts/test-server.sh).
// Environment: CLOUDY_TEST_SERVER, CLOUDY_TEST_USER, CLOUDY_TEST_PASSWORD.
#ifndef CLOUDY_TST_SERVER_H
#define CLOUDY_TST_SERVER_H

#include <QtTest>

#include <QNetworkReply>
#include <QQmlEngine>

#include "client.h"
#include "davparser.h"
#include "filemodel.h"
#include "foldersync.h"
#include "network.h"
#include "settings.h"
#include "transfers.h"

class TestServer : public QObject
{
    Q_OBJECT

    Client *client;
    Settings *settings;
    Network *network;
    Transfers *transfers;
    QTemporaryDir dir;
    QJSEngine engine;
    QString folder;

    QString make(const QString &name, int size, int seed)
    {
        QByteArray data(size, 0);
        quint32 x = quint32(seed) * 2654435761u + 1;
        for (int i = 0; i < size; ++i) {
            x = x * 1664525u + 1013904223u;
            data[i] = char(x >> 24);
        }
        QFile f(dir.path() + "/" + name);
        f.open(QIODevice::WriteOnly);
        f.write(data);
        return f.fileName();
    }
    static QByteArray hash(const QString &path)
    {
        QFile f(path);
        QCryptographicHash h(QCryptographicHash::Sha256);
        return f.open(QIODevice::ReadOnly) && h.addData(&f) ? h.result() : QByteArray();
    }
    QString state(int row) { return transfers->data(transfers->index(row), Transfers::StateRole).toString(); }
    QString last() { return state(transfers->count() - 1); }
    QVariantMap entry(const QString &path)
    {
        QVariantMap result;
        bool done = false;
        QNetworkRequest r = client->request(client->davUrl(client->filesRoot() + path));
        r.setRawHeader("Depth", "0");
        client->send("PROPFIND", r, Dav::propfindBody(), this, [&](QNetworkReply *reply) {
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QByteArray body = reply->readAll();
            if (status != 207 && status != 404)
                qWarning() << path << status << reply->errorString() << body.left(500);
            const auto l = Dav::parse(body, client->filesRoot());
            if (!l.isEmpty())
                result = l.first().toMap();
            done = true;
        });
        for (int i = 0; i < 400 && !done; ++i)
            QTest::qWait(50);
        return result;
    }
    // Calls an operation as QML does and waits for callback(error, data).
    QVariant result;
    QString call(std::function<void(const QJSValue &)> operation)
    {
        engine.globalObject().setProperty("done", false);
        operation(engine.evaluate("(function(e, d) { error = e; data = d; done = true })"));
        for (int i = 0; i < 600 && !engine.globalObject().property("done").toBool(); ++i)
            QTest::qWait(50);
        if (!engine.globalObject().property("done").toBool())
            return "no answer";
        result = engine.globalObject().property("data").toVariant();
        return engine.globalObject().property("error").toString();
    }
    bool exists(const QString &path) { return !entry(path).isEmpty(); }
    void downloadMatches(const QString &remote, const QString &source)
    {
        const QVariantMap e = entry(remote);
        QVERIFY(!e.isEmpty());
        transfers->removeLocal(remote);
        transfers->download(e);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 60000);
        QCOMPARE(hash(transfers->localFile(e)), hash(source));
    }

private slots:
    void initTestCase()
    {
        client = new Client(this);
        settings = new Settings(this);
        network = new Network(this);
        transfers = new Transfers(client, settings, network, this);
        const QString user = qgetenv("CLOUDY_TEST_USER");
        client->setAccount("test" + QString::number(QDateTime::currentMSecsSinceEpoch()),
                           qgetenv("CLOUDY_TEST_SERVER"), user, user, qgetenv("CLOUDY_TEST_PASSWORD"));
        folder = QString::fromUtf8("/tëst #%") + QString::number(QDateTime::currentMSecsSinceEpoch());
        QSignalSpy changed(client, &Client::folderChanged);
        client->createFolder(nullptr, folder, QJSValue());
        QVERIFY(changed.wait(20000));
    }
    void smallFile()
    {
        const QString f = make(QString::fromUtf8("smäll 1%.bin"), 70000, 1);
        transfers->upload(QUrl::fromLocalFile(f), folder);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 30000);
        downloadMatches(folder + QString::fromUtf8("/smäll 1%.bin"), f);
    }
    void emptyFile()
    {
        const QString f = make("empty.txt", 0, 1);
        transfers->upload(QUrl::fromLocalFile(f), folder);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 30000);
        downloadMatches(folder + "/empty.txt", f);
    }
    void conflictKeepsTheServersFile()
    {
        const QString remote = folder + "/c.bin";
        const QString first = make("c.bin", 5000, 2);
        const QByteArray original = hash(first);
        transfers->upload(QUrl::fromLocalFile(first), folder);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 30000);
        const QString second = make("c.bin", 6000, 3);
        transfers->upload(QUrl::fromLocalFile(second), folder);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("conflict"), 30000);
        const int row = transfers->count() - 1;
        QVariantMap e = entry(remote);
        QCOMPARE(e.value("size").toInt(), 5000);
        transfers->download(e);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 30000);
        QCOMPARE(hash(transfers->localFile(e)), original);
        transfers->resolve(row, "replace");
        QTRY_COMPARE_WITH_TIMEOUT(state(row), QString("done"), 30000);
        downloadMatches(remote, second);
    }
    void largeFileInterrupted()
    {
        const QString f = make("large.bin", 110 * 1024 * 1024 + 123, 4);
        transfers->upload(QUrl::fromLocalFile(f), folder);
        const auto sent = [this]() {
            return transfers->data(transfers->index(transfers->count() - 1), Transfers::DoneRole).toLongLong();
        };
        QTRY_VERIFY_WITH_TIMEOUT(sent() > 12 * 1024 * 1024, 60000);
        settings->setWifiOnly(true); // no effect here; what stops it is the account being reloaded
        settings->setWifiOnly(false);
        emit client->accountChanged();
        QTRY_VERIFY_WITH_TIMEOUT(sent() >= 10 * 1024 * 1024, 20000); // went on, not from the start
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 90000);
        downloadMatches(folder + "/large.bin", f);
    }
    void largeConflict()
    {
        const QString f = make("large.bin", 21 * 1024 * 1024, 5);
        transfers->upload(QUrl::fromLocalFile(f), folder);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("conflict"), 30000);
        transfers->resolve(transfers->count() - 1, "replace");
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 90000);
        downloadMatches(folder + "/large.bin", f);
    }
    void downloadContinues()
    {
        const QVariantMap e = entry(folder + "/large.bin");
        const QString local = transfers->localFile(e);
        QVERIFY(!local.isEmpty());
        const QByteArray whole = hash(local);
        // The first part marked, to see that it is kept and only the rest is fetched.
        QFile f(local);
        QVERIFY(f.open(QIODevice::ReadWrite) && f.resize(1000000) && f.seek(0) && f.write("KEPT") == 4);
        f.close();
        QVERIFY(QFile::rename(local, Transfers::partPath(local, e.value("etag").toString())));
        transfers->download(e);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 60000);
        QVERIFY(hash(local) != whole);
        QFile again(local);
        QVERIFY(again.open(QIODevice::ReadOnly));
        QCOMPARE(again.size(), qint64(21 * 1024 * 1024));
        QCOMPARE(again.read(4), QByteArray("KEPT"));
    }
    void sameFileAgain()
    {
        const QString f = make("same.bin", 3000, 6);
        transfers->upload(QUrl::fromLocalFile(f), folder);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 30000);
        transfers->upload(QUrl::fromLocalFile(f), folder);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 30000); // no conflict
    }
    void moveCopyFavorite()
    {
        const QString a = folder + "/a.txt", b = folder + "/b #.txt", c = folder + "/c.txt";
        QCOMPARE(call([&](const QJSValue &cb) { client->createFile(this, a, "one", cb); }), QString());
        QVERIFY(!call([&](const QJSValue &cb) { client->createFile(this, a, "two", cb); }).isEmpty());
        QCOMPARE(call([&](const QJSValue &cb) { client->copy(this, a, b, cb); }), QString());
        QVERIFY(!call([&](const QJSValue &cb) { client->move(this, a, b, cb); }).isEmpty()); // b is taken
        QVERIFY(exists(a) && exists(b));
        QCOMPARE(call([&](const QJSValue &cb) { client->move(this, a, c, cb); }), QString());
        QVERIFY(!exists(a) && exists(c));
        QCOMPARE(call([&](const QJSValue &cb) { client->setFavorite(this, c, true, cb); }), QString());
        QVERIFY(entry(c).value("favorite").toBool());
        QCOMPARE(call([&](const QJSValue &cb) { client->setFavorite(this, c, false, cb); }), QString());
        QVERIFY(!entry(c).value("favorite").toBool());
    }
    void textCommentsVersionsLock()
    {
        const QString path = folder + "/text.txt";
        QCOMPARE(call([&](const QJSValue &cb) { client->createFile(this, path, "first", cb); }), QString());
        QTest::qWait(1100); // versions are named by the second
        QCOMPARE(call([&](const QJSValue &cb) { client->loadText(this, path, cb); }), QString());
        const QString etag = result.toMap().value("etag").toString();
        QVERIFY(result.toMap().value("text").toString() == "first" && result.toMap().value("editable").toBool());
        QCOMPARE(call([&](const QJSValue &cb) { client->saveText(this, path, etag, "second", false, cb); }), QString());
        // Changed since: must not be overwritten.
        QVERIFY(!call([&](const QJSValue &cb) { client->saveText(this, path, etag, "third", false, cb); }).isEmpty());
        const QString id = entry(path).value("fileId").toString();
        QCOMPARE(call([&](const QJSValue &cb) { client->versions(this, id, cb); }), QString());
        QVERIFY(!result.toList().isEmpty());
        const QString version = result.toList().last().toMap().value("id").toString();
        QCOMPARE(call([&](const QJSValue &cb) { client->restoreVersion(this, id, version, path, cb); }), QString());
        QCOMPARE(call([&](const QJSValue &cb) { client->loadText(this, path, cb); }), QString());
        QCOMPARE(result.toMap().value("text").toString(), QString("first"));
        const QString text = QString::fromUtf8("Grüße <b>&");
        QCOMPARE(call([&](const QJSValue &cb) { client->addComment(this, id, text, cb); }), QString());
        QCOMPARE(call([&](const QJSValue &cb) { client->comments(this, id, cb); }), QString());
        QCOMPARE(result.toList().size(), 1);
        QCOMPARE(result.toList().first().toMap().value("text").toString(), text);
        QVERIFY(result.toList().first().toMap().value("date").toDateTime().isValid());
        QCOMPARE(call([&](const QJSValue &cb) { client->setLocked(this, path, true, cb); }), QString());
        QVERIFY(entry(path).value("locked").toBool());
        QCOMPARE(call([&](const QJSValue &cb) { client->setLocked(this, path, false, cb); }), QString());
        QVERIFY(!entry(path).value("locked").toBool());
    }
    void share()
    {
        const QString api = "apps/files_sharing/api/v1/shares";
        const QString path = folder + "/same.bin";
        QCOMPARE(call([&](const QJSValue &cb) { client->ocs(this, "POST", api, {{"path", path}, {"shareType", 3}}, cb); }), QString());
        const QString id = result.toMap().value("id").toString();
        QVERIFY(result.toMap().value("url").toString().contains("/s/"));
        QCOMPARE(call([&](const QJSValue &cb) { client->ocs(this, "PUT", api + "/" + id, {{"password", "Long & s%fe pässword 1"}}, cb); }), QString());
        QCOMPARE(call([&](const QJSValue &cb) { client->ocs(this, "PUT", api + "/" + id, {{"expireDate", "2099-01-02"}}, cb); }), QString());
        QCOMPARE(call([&](const QJSValue &cb) { client->ocs(this, "GET", api, {{"path", path}}, cb); }), QString());
        const QVariantMap s = result.toList().first().toMap();
        QVERIFY(!s.value("password").toString().isEmpty() && s.value("expiration").toString().startsWith("2099-01-02"));
        QVERIFY(entry(path).value("shared").toBool());
        QCOMPARE(call([&](const QJSValue &cb) { client->ocs(this, "DELETE", api + "/" + id, {}, cb); }), QString());
        QVERIFY(!entry(path).value("shared").toBool());
    }
    // What ShareOptionsPage sends, and that the server understands it that way.
    void shareOptions()
    {
        const QString shares = "apps/files_sharing/api/v1/shares", path = folder + "/options";
        QCOMPARE(call([&](const QJSValue &cb) { client->createFolder(this, path, cb); }), QString());
        const auto create = [&](const QVariantMap &values) {
            return call([&](const QJSValue &cb) { client->ocs(this, "POST", shares, values, cb); });
        };
        QString id;
        const auto update = [&](const QVariantMap &values) {
            return call([&](const QJSValue &cb) { client->ocs(this, "PUT", shares + "/" + id, values, cb); });
        };
        // A file request: a visitor can't read, and the answer has all the page needs.
        QCOMPARE(create({{"path", path}, {"shareType", 3}, {"permissions", 4}}), QString());
        id = result.toMap()["id"].toString();
        QCOMPARE(result.toMap()["permissions"].toInt() & 15, 4);
        QCOMPARE(update({{"permissions", 15}}), QString());
        QCOMPARE(result.toMap()["permissions"].toInt() & 15, 15);
        QCOMPARE(update({{"permissions", 5}}), QString());
        QCOMPARE(result.toMap()["permissions"].toInt() & 15, 5);
        QCOMPARE(update({{"hideDownload", "true"}}), QString());
        QCOMPARE(result.toMap()["hide_download"].toInt(), 1);
        QCOMPARE(update({{"hideDownload", "false"}}), QString());
        QCOMPARE(result.toMap()["hide_download"].toInt(), 0);
        const QString note = QString::fromUtf8("Bitte bis Freitag & danke\nzweite Zeile ü");
        QCOMPARE(update({{"note", note}}), QString());
        QCOMPARE(result.toMap()["note"].toString(), note);
        QCOMPARE(update({{"note", ""}}), QString());
        QCOMPARE(result.toMap()["note"].toString(), QString());

        transfers->upload(QUrl::fromLocalFile(make("limited.bin", 10, 9)), folder);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 30000);
        QCOMPARE(create({{"path", folder + "/limited.bin"}, {"shareType", 3}}), QString());
        const QString limit = "apps/files_downloadlimit/api/v1/" + result.toMap()["token"].toString() + "/limit";
        QCOMPARE(call([&](const QJSValue &cb) { client->ocs(this, "PUT", limit, {{"limit", 3}}, cb); }), QString());
        QCOMPARE(call([&](const QJSValue &cb) { client->ocs(this, "GET", limit, {}, cb); }), QString());
        QCOMPARE(result.toMap()["limit"].toInt(), 3);
        QCOMPARE(result.toMap()["count"].toInt(), 0);
        QCOMPARE(call([&](const QJSValue &cb) { client->ocs(this, "DELETE", limit, {}, cb); }), QString());
        QCOMPARE(call([&](const QJSValue &cb) { client->ocs(this, "GET", limit, {}, cb); }), QString());
        QCOMPARE(result.toMap()["limit"].toInt(), 0);
    }
    void leaveShare()
    {
        if (qEnvironmentVariableIsEmpty("CLOUDY_TEST_OTHER_PASSWORD"))
            QSKIP("needs a second user");
        const QString path = folder + "/for other";
        QCOMPARE(call([&](const QJSValue &cb) { client->createFolder(this, path, cb); }), QString());
        QCOMPARE(call([&](const QJSValue &cb) { client->createFile(this, path + "/a.txt", "mine", cb); }), QString());
        const auto share = [&]() {
            return call([&](const QJSValue &cb) {
                client->ocs(this, "POST", "apps/files_sharing/api/v1/shares",
                            {{"path", path}, {"shareType", 0}, {"shareWith", "other"}, {"permissions", 31}}, cb);
            });
        };
        QCOMPARE(share(), QString());
        const QString id = result.toMap()["id"].toString();
        QCOMPARE(call([&](const QJSValue &cb) {
            client->ocs(this, "PUT", "apps/files_sharing/api/v1/shares/" + id,
                        {{"attributes", "[{\"scope\":\"permissions\",\"key\":\"download\",\"value\":false}]"}}, cb);
        }), QString());
        QVERIFY(result.toMap()["attributes"].toString().contains("\"value\":false"));
        QVERIFY(!entry(path)["received"].toBool()); // not for the owner

        Client *own = client;
        Client other;
        other.setAccount("other", qgetenv("CLOUDY_TEST_SERVER"), "other", "other", qgetenv("CLOUDY_TEST_OTHER_PASSWORD"));
        client = &other;
        const QVariantMap root = entry("/for other"), inside = entry("/for other/a.txt");
        const QString left = call([&](const QJSValue &cb) { client->remove(this, "/for other", cb); });
        const bool gone = !exists("/for other");
        client = own;
        QVERIFY(root["received"].toBool());
        QVERIFY(!inside.isEmpty() && !inside["received"].toBool());
        QCOMPARE(left, QString());
        QVERIFY(gone);
        QVERIFY(exists(path + "/a.txt")); // the owner has lost nothing
    }
    void trash()
    {
        const QString path = folder + "/same.bin";
        QCOMPARE(call([&](const QJSValue &cb) { client->remove(this, path, cb); }), QString());
        QVERIFY(!exists(path));
        FileModel::setShared(client, settings);
        FileModel list;
        list.setProperty("view", "trash");
        list.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(list.loaded(), 20000);
        QString deleted;
        for (int i = 0; i < list.count(); ++i) {
            if (list.get(i).value("originalPath").toString() == path)
                deleted = list.get(i).value("path").toString();
        }
        QVERIFY(!deleted.isEmpty());
        QCOMPARE(call([&](const QJSValue &cb) { client->restore(this, deleted, path, cb); }), QString());
        QVERIFY(exists(path));
    }
    // Uses the example photos of a new account.
    void albums()
    {
        const auto list = [this]() {
            const QString error = call([&](const QJSValue &cb) { client->albums(this, cb); });
            return error.isEmpty() ? result.toList() : QVariantList{error};
        };
        const auto find = [&list](const QString &name) {
            for (const QVariant &v : list()) {
                if (v.toMap().value("name").toString() == name)
                    return v.toMap();
            }
            return QVariantMap();
        };
        QTRY_VERIFY_WITH_TIMEOUT(client->apps().contains("photos") && client->apps().contains("dashboard"), 20000);
        const QString stamp = QString::number(QDateTime::currentMSecsSinceEpoch());
        const QString name = QString::fromUtf8("Älbum #% ") + stamp, other = "Other " + stamp;
        const QString photo = folder + QString::fromUtf8("/Frög #1.jpg");
        QCOMPARE(call([&](const QJSValue &cb) { client->copy(this, "/Photos/Frog.jpg", photo, cb); }), QString());
        QCOMPARE(call([&](const QJSValue &cb) { client->createAlbum(this, name, cb); }), QString());
        QVERIFY(!call([&](const QJSValue &cb) { client->createAlbum(this, name, cb); }).isEmpty());
        const QString path = find(name).value("path").toString();
        QCOMPARE(path, "/albums/" + name);
        QCOMPARE(call([&](const QJSValue &cb) { client->addToAlbum(this, photo, path, cb); }), QString());
        QCOMPARE(call([&](const QJSValue &cb) { client->addToAlbum(this, photo, path, cb); }), QString()); // again
        const QString id = entry(photo).value("fileId").toString();
        QCOMPARE(find(name).value("count").toInt(), 1);
        QCOMPARE(find(name).value("photo").toString(), id);

        QCOMPARE(call([&](const QJSValue &cb) { client->createAlbum(this, other, cb); }), QString());
        QVERIFY(!call([&](const QJSValue &cb) { client->renameAlbum(this, path, other, cb); }).isEmpty()); // taken
        QCOMPARE(find(name).value("count").toInt(), 1);
        QCOMPARE(call([&](const QJSValue &cb) { client->removeFromAlbums(this, "/albums/" + other, cb); }), QString());
        QCOMPARE(call([&](const QJSValue &cb) { client->renameAlbum(this, path, other, cb); }), QString());

        FileModel::setShared(client, settings);
        FileModel photos;
        photos.setProperty("view", "album");
        photos.setProperty("path", "/albums/" + other);
        photos.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(photos.loaded() && !photos.busy(), 20000);
        QCOMPARE(photos.count(), 1);
        QCOMPARE(photos.get(0).value("name").toString(), QString::fromUtf8("Frög #1.jpg"));
        QCOMPARE(photos.get(0).value("fileId").toString(), id);
        QCOMPARE(call([&](const QJSValue &cb) { client->find(this, id, cb); }), QString());
        QCOMPARE(result.toMap().value("path").toString(), photo);

        const QString place = photos.get(0).value("path").toString();
        QCOMPARE(call([&](const QJSValue &cb) { client->removeFromAlbums(this, place, cb); }), QString());
        QCOMPARE(find(other).value("count").toInt(), 0);
        QVERIFY(exists(photo));
        QCOMPARE(call([&](const QJSValue &cb) { client->addToAlbum(this, photo, "/albums/" + other, cb); }), QString());
        QCOMPARE(call([&](const QJSValue &cb) { client->removeFromAlbums(this, "/albums/" + other, cb); }), QString());
        QVERIFY(find(other).isEmpty());
        QVERIFY(exists(photo)); // deleting an album keeps its photos

        FileModel media; // of one folder
        media.setProperty("view", "image");
        media.setProperty("path", folder);
        media.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(media.loaded() && !media.busy(), 20000);
        QCOMPARE(media.count(), 1);
        QCOMPARE(media.get(0).value("path").toString(), photo);
        QCOMPARE(call([&](const QJSValue &cb) { client->find(this, "999999999", cb); }), QString());
        QVERIFY(!result.toMap().contains("path"));
    }
    void dashboard()
    {
        const QString api = "apps/dashboard/api/";
        QCOMPARE(call([&](const QJSValue &cb) { client->ocs(this, "GET", api + "v1/widgets", {}, cb); }), QString());
        QVERIFY(!result.toMap().value("activity").toMap().value("title").toString().isEmpty());
        QCOMPARE(call([&](const QJSValue &cb) { client->ocs(this, "GET", api + "v2/widget-items",
            {{"widgets[0]", "activity"}, {"widgets[1]", "files-favorites"}, {"limit", 5}}, cb); }), QString());
        QVERIFY(result.toMap().value("activity").toMap().contains("items"));
        QVERIFY(result.toMap().contains("files-favorites"));
    }
    void personalAndTeam()
    {
        const auto paths = [](const QString &view) {
            FileModel list;
            list.setProperty("view", view);
            list.refresh();
            QStringList found;
            for (int i = 0; i < 400 && (!list.loaded() || list.busy()); ++i)
                QTest::qWait(50);
            for (int i = 0; i < list.count(); ++i)
                found << list.get(i).value("path").toString();
            return found;
        };
        const QStringList all = paths("files"), own = paths("personal");
        QVERIFY(own.contains(folder));
        if (!client->capabilities().value("groupfolders").toMap().value("hasGroupFolders").toBool())
            QSKIP("this server has no team folders");
        const QStringList team = paths("team");
        QVERIFY(!team.isEmpty());
        for (const QString &path : team)
            QVERIFY(all.contains(path) && !own.contains(path));
    }
    void searchFilters()
    {
        const QString path = folder + "/filters";
        QCOMPARE(call([&](const QJSValue &cb) { client->createFolder(this, path, cb); }), QString());
        QCOMPARE(call([&](const QJSValue &cb) { client->createFolder(this, path + "/report", cb); }), QString());
        for (const QString &name : {QString("report.pdf"), QString("report.odt"), QString("report.md"), QString("report.jpg"),
                                    QString("report.mp3"), QString("other.docx"), QString("old report.pdf")}) {
            QNetworkRequest r = client->request(client->davUrl(client->filesRoot() + path + '/' + name));
            if (name.startsWith("old"))
                r.setRawHeader("X-OC-Mtime", QByteArray::number(QDateTime::currentMSecsSinceEpoch() / 1000 - 40 * 86400));
            bool done = false;
            client->send("PUT", r, "x", this, [&done](QNetworkReply *reply) { done = Client::ok(reply); });
            QTRY_VERIFY_WITH_TIMEOUT(done, 20000);
        }
        const auto found = [&path](const QString &query, const QString &type, int days) {
            FileModel list;
            list.setProperty("view", "search");
            list.setProperty("path", path);
            list.setProperty("query", query);
            list.setProperty("type", type);
            list.setProperty("days", days);
            list.refresh();
            for (int i = 0; i < 200 && list.busy(); ++i)
                QTest::qWait(50);
            if (!list.error().isEmpty())
                return list.error();
            QStringList names;
            for (int i = 0; i < list.count(); ++i)
                names << list.get(i)["name"].toString();
            names.sort();
            return names.join(' ');
        };
        QCOMPARE(found("REPORT", "document", 0), QString("old report.pdf report.md report.odt report.pdf"));
        QCOMPARE(found("report", "document", 31), QString("report.md report.odt report.pdf"));
        QCOMPARE(found("", "document", 31), QString("other.docx report.md report.odt report.pdf"));
        QCOMPARE(found("", "image", 0), QString("report.jpg"));
        QCOMPARE(found("", "audio", 7), QString("report.mp3"));
        QCOMPARE(found("report", "folder", 0), QString("report"));
        QCOMPARE(found("old", "", 365), QString("old report.pdf"));
        QCOMPARE(found("", "", 0), QString()); // nothing was asked for
    }
    void views()
    {
        for (const QString &view : {QString("files"), QString("favorites"), QString("recent"), QString("media"), QString("search")}) {
            FileModel list;
            list.setProperty("view", view);
            list.setProperty("query", "same");
            list.refresh();
            QTRY_VERIFY_WITH_TIMEOUT(list.loaded(), 20000);
            QVERIFY2(list.error().isEmpty(), qPrintable(view));
            if (view == "search")
                QVERIFY(list.count() >= 1);
        }
    }
    void cleanupTestCase()
    {
        QSignalSpy changed(client, &Client::folderChanged);
        client->remove(nullptr, folder, QJSValue());
        QVERIFY(changed.wait(30000));
    }
    // Two-way synchronisation with everything a real server does to ETags, times and folders.
    void synchronisedFolder()
    {
        const auto put = [this](const QString &path, const QByteArray &data) {
            bool done = false;
            client->send("PUT", client->request(client->davUrl(client->filesRoot() + path)), data, this, [&](QNetworkReply *) { done = true; });
            for (int i = 0; i < 400 && !done; ++i)
                QTest::qWait(20);
        };
        const auto read = [](const QString &path) {
            QFile f(path);
            return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(none)");
        };
        const QString remote = folder + "/sync", local = dir.path() + "/home/Docs";
        QCOMPARE(call([&](const QJSValue &cb) { client->createFolder(this, remote, cb); }), QString());
        QCOMPARE(call([&](const QJSValue &cb) { client->createFolder(this, remote + QString::fromUtf8("/ü 1"), cb); }), QString());
        put(remote + QString::fromUtf8("/ü 1/a.txt"), "server");
        QVERIFY(QDir().mkpath(local + "/neu/tief"));
        QVERIFY(QFile::copy(make("big.bin", 21 * 1024 * 1024, 77), local + "/neu/tief/big.bin")); // in chunks
        QVERIFY(QFile::copy(make("small.bin", 1000, 78), local + "/small.bin"));
        FolderSync sync(client, transfers);
        sync.settle = -5000;
        const auto state = [&sync]() { return sync.folders().value(0).toMap(); };
        const auto run = [&]() {
            sync.sync();
            for (int i = 0; i < 3000 && state()["busy"].toBool(); ++i)
                QTest::qWait(20);
            QCOMPARE(state()["error"].toString(), QString());
            QVERIFY(!state()["busy"].toBool());
        };
        QCOMPARE(sync.add(remote, local, true), QString());
        run();
        QCOMPARE(read(local + QString::fromUtf8("/ü 1/a.txt")), QByteArray("server"));
        QCOMPARE(entry(remote + "/neu/tief/big.bin")["size"].toLongLong(), 21 * 1024 * 1024LL);
        QCOMPARE(entry(remote + "/small.bin")["size"].toLongLong(), 1000LL);

        // The ETags that came with the uploads are those of the lists: nothing is copied back.
        QSignalSpy copied(transfers, &Transfers::synced);
        run();
        QCOMPARE(copied.size(), 0);
        QVERIFY(transfers->isSynced(entry(remote + "/neu/tief/big.bin")));
        QVERIFY(transfers->isSynced(entry(remote + "/small.bin")));

        QTest::qWait(1100);
        put(remote + QString::fromUtf8("/ü 1/a.txt"), "changed there"); // deep below: is it noticed?
        { QFile f(local + "/small.bin"); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("changed here"); }
        run();
        QCOMPARE(read(local + QString::fromUtf8("/ü 1/a.txt")), QByteArray("changed there"));
        QCOMPARE(entry(remote + "/small.bin")["size"].toInt(), 12);

        QTest::qWait(1100);
        put(remote + "/small.bin", "there again");
        { QFile f(local + "/small.bin"); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("here again, longer"); }
        run();
        QCOMPARE(read(local + "/small.bin"), QByteArray("there again"));
        QCOMPARE(read(local + "/small (phone).bin"), QByteArray("here again, longer"));
        QCOMPARE(entry(remote + "/small (phone).bin")["size"].toInt(), 18);

        QVERIFY(QFile::remove(local + "/small.bin"));
        QVERIFY(QFile::remove(local + "/small (phone).bin"));
        QCOMPARE(call([&](const QJSValue &cb) { client->remove(this, remote + QString::fromUtf8("/ü 1"), cb); }), QString());
        run();
        QCOMPARE(state()["gone"].toInt(), 3);
        put(remote + "/small.bin", "new after the question"); // must not be deleted
        sync.decide(state()["id"].toInt(), true);
        QTest::qWait(500);
        run();
        QVERIFY(!exists(remote + "/small (phone).bin"));
        QVERIFY(!QFile::exists(local + QString::fromUtf8("/ü 1")));
        QCOMPARE(read(local + "/small.bin"), QByteArray("new after the question"));
        sync.remove(state()["id"].toInt());
        transfers->syncedFile = nullptr;
    }
    void foldersByDate()
    {
        bool made = false, done = false;
        client->makeFolder(folder + "/Photos/2026/12", this, [&](bool ok) { made = ok; done = true; });
        QTRY_VERIFY(done);
        QVERIFY(made && exists(folder + "/Photos/2026/12"));
        done = false;
        client->makeFolder(folder + "/Photos/2026/12", this, [&](bool ok) { made = ok; done = true; }); // is there
        QTRY_VERIFY(done);
        QVERIFY(made);
    }
    void musicIsFound()
    {
        QFile f(dir.path() + "/10 song.mp3");
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write("ID3") == 3);
        f.close();
        transfers->upload(QUrl::fromLocalFile(f.fileName()), folder);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 30000);
        FileModel model;
        model.setProperty("view", "audio");
        model.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(!model.busy(), 20000);
        bool found = false;
        for (const QVariant &t : model.tracks())
            found |= t.toMap()["path"].toString() == folder + "/10 song.mp3";
        QVERIFY(found);
    }
};

#endif
