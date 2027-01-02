// SPDX-License-Identifier: GPL-3.0-only
// Transfers, lists and accounts against the fake server.
#ifndef CLOUDY_TST_OFFLINE_H
#define CLOUDY_TST_OFFLINE_H

#include <QtTest>

#include <QSqlDatabase>
#include <QSqlQuery>

#include <QNetworkAccessManager>
#include <QNetworkReply>

#include "accounts.h"
#include "autoupload.h"
#include "client.h"
#include "errorlog.h"
#include "fake_secretstore.h"
#include "fake_server.h"
#include "filemodel.h"
#include "http.h"
#include "network.h"
#include "settings.h"
#include "transfers.h"

class TestOffline : public QObject
{
    Q_OBJECT

    FakeServer server;
    Client *client;
    Settings *settings;
    Network *network;
    Transfers *transfers;
    QTemporaryDir dir;

    static QString database()
    {
        return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/transfers.sqlite";
    }
    QString state(int row) { return transfers->data(transfers->index(row), Transfers::StateRole).toString(); }
    QString last() { return state(transfers->count() - 1); }
    static QVariantMap file(const QString &path, const QString &etag, int size)
    {
        return {{"path", path}, {"etag", etag}, {"size", size}, {"fileId", "1"}, {"isDir", false}};
    }
    static QByteArray content(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(no file)");
    }
    static void write(const QString &path, const QByteArray &data)
    {
        QDir().mkpath(QFileInfo(path).path());
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(data) == data.size());
    }
    void serve(const QByteArray &body)
    {
        server.answer = [body](const FakeRequest &) {
            return FakeServer::reply("200 OK", body, "Last-Modified: Thu, 24 Dec 2026 10:10:00 GMT\r\n");
        };
    }

private slots:
    void initTestCase()
    {
        QVERIFY(server.listen(QHostAddress::LocalHost));
        // The tables as 0.3.2 made them: they have to be brought up to date.
        QDir().mkpath(QFileInfo(database()).path());
        QFile::remove(database());
        {
            QSqlDatabase old = QSqlDatabase::addDatabase("QSQLITE", "old");
            old.setDatabaseName(database());
            QVERIFY(old.open());
            QVERIFY(QSqlQuery(old).exec("CREATE TABLE files (account TEXT, remote TEXT, local TEXT, etag TEXT, "
                                        "size INTEGER, PRIMARY KEY (account, remote))"));
        }
        QSqlDatabase::removeDatabase("old");
        client = new Client(this);
        settings = new Settings(this);
        network = new Network(this);
        transfers = new Transfers(client, settings, network, this);
        FileModel::setShared(client, settings);
    }
    void init() // a new account, so that every test starts with an empty queue
    {
        static int n = 0;
        QDir(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + "/Cloudy/u@127.0.0.1").removeRecursively();
        server.answer = [](const FakeRequest &) { return FakeServer::reply("404 Not Found"); };
        server.seen.clear();
        transfers->pause = 2000;
        settings->store().remove("transfers/downloads");
        client->setAccount("offline" + QString::number(++n), server.address(), "u", "u", "secret");
        QTRY_COMPARE(server.seen.size(), 3); // what the client asks about the server
        server.seen.clear();
    }

    void downloadGoesOnAfterABreak()
    {
        const QByteArray body = QByteArray(60000, 'a') + QByteArray(40000, 'b');
        server.answer = [body](const FakeRequest &r) {
            if (r.header("Range") == "bytes=60000-")
                return "HTTP/1.1 206 Partial Content\r\nConnection: close\r\nContent-Range: bytes 60000-99999/100000\r\n"
                       "Content-Length: 40000\r\n\r\n" + body.mid(60000);
            QByteArray whole = FakeServer::reply("200 OK", body);
            whole.chop(40000);
            return whole;
        };
        const QVariantMap e = file("/a.bin", "\"1\"", body.size());
        transfers->download(e);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 15000); // by itself
        QCOMPARE(content(transfers->localFile(e)), body);
        QCOMPARE(server.seen.size(), 2);
    }
    void brokenAnswerIsANetworkError()
    {
        server.answer = [](const FakeRequest &) { return QByteArray("HTTP/1.1 200 OK\r\nContent-Length: 9\r\n\r\nabc"); };
        QString error;
        bool done = false;
        client->send("GET", client->request(client->davUrl("/x")), QByteArray(), this, [&](QNetworkReply *reply) {
            error = Client::errorText(reply);
            done = true;
        });
        QTRY_VERIFY(done);
        QCOMPARE(error, QString("cloudy-err-network")); // the tests have no texts, only their ids
    }
    void editedFileStays()
    {
        QSignalSpy kept(transfers, &Transfers::keptLocal);
        serve("version 1");
        const QVariantMap one = file("/d.txt", "\"1\"", 9);
        transfers->download(one);
        QTRY_COMPARE(last(), QString("done"));
        const QString local = transfers->localFile(one);
        QCOMPARE(content(local), QByteArray("version 1"));

        write(local, "my own words");
        QCOMPARE(transfers->localFile(one), local); // opening it again shows the edited one

        serve("version 2");
        const QVariantMap two = file("/d.txt", "\"2\"", 9);
        transfers->download(two);
        QTRY_COMPARE(last(), QString("done"));
        QCOMPARE(content(local), QByteArray("my own words"));
        const QString second = transfers->localFile(two);
        QVERIFY(second != local);
        QCOMPARE(content(second), QByteArray("version 2"));
        QCOMPARE(kept.size(), 1);

        serve("version 3"); // replaces the unchanged second one, not a fourth file
        const QVariantMap three = file("/d.txt", "\"3\"", 9);
        transfers->download(three);
        QTRY_COMPARE(last(), QString("done"));
        QCOMPARE(transfers->localFile(three), second);
        QCOMPARE(content(second), QByteArray("version 3"));
        QCOMPARE(content(local), QByteArray("my own words"));
        QCOMPARE(QFileInfo(local).dir().entryList(QDir::Files | QDir::Hidden).size(), 2); // nothing left over
    }
    void editedToTheSameSizeStays()
    {
        serve("version 1");
        const QVariantMap one = file("/s.txt", "\"1\"", 9);
        transfers->download(one);
        QTRY_COMPARE(last(), QString("done"));
        const QString local = transfers->localFile(one);
        write(local, "version X");
        serve("version 2");
        transfers->download(file("/s.txt", "\"2\"", 9));
        QTRY_COMPARE(last(), QString("done"));
        QCOMPARE(content(local), QByteArray("version X"));
    }
    void downloadsGoWhereTheUserWants()
    {
        QTemporaryDir place;
        const QString chosen = place.path() + "/card/Files", usual = transfers->downloadFolder();
        QDir().mkpath(chosen);
        serve("version 1");
        const QVariantMap one = file("/a/w.txt", "\"1\"", 9), other = file("/o.txt", "\"1\"", 9);
        transfers->download(one);
        transfers->download(other);
        QTRY_COMPARE(last(), QString("done"));
        const QString before = transfers->localFile(one), edited = transfers->localFile(other);
        QVERIFY(before.startsWith(usual + "/Cloudy/u@127.0.0.1/"));
        write(edited, "my own words");

        // Not these, and then nothing changes.
        for (const QString &no : {QDir::homePath(), QFileInfo(QDir::homePath()).path(), QString("/"), QString("/tmp"),
                                  QString(), chosen + "/none", before})
            QVERIFY2(!transfers->setDownloadFolder(no).isEmpty(), qPrintable(no));
        QCOMPARE(transfers->downloadFolder(), usual);

        QSignalSpy changed(transfers, &Transfers::downloadFolderChanged);
        QCOMPARE(transfers->setDownloadFolder(chosen + "/"), QString());
        QCOMPARE(transfers->downloadFolder(), chosen);
        QCOMPARE(changed.size(), 1);
        QCOMPARE(content(before), QByteArray("version 1")); // stays, and is still known
        QCOMPARE(transfers->localFile(one), before);

        // A newer version goes to the new place; the old one only goes if nobody edited it.
        serve("version 2");
        const QVariantMap two = file("/a/w.txt", "\"2\"", 9), otherTwo = file("/o.txt", "\"2\"", 9);
        transfers->download(two);
        transfers->download(otherTwo);
        QTRY_COMPARE(last(), QString("done"));
        QCOMPARE(transfers->localFile(two), chosen + "/Cloudy/u@127.0.0.1/a/w.txt");
        QCOMPARE(content(transfers->localFile(two)), QByteArray("version 2"));
        QVERIFY(!QFileInfo::exists(before));
        QCOMPARE(content(edited), QByteArray("my own words"));
        QCOMPARE(content(transfers->localFile(otherTwo)), QByteArray("version 2"));
        QVERIFY(transfers->localFile(otherTwo).startsWith(chosen));

        // Without the memory card nothing is created in its place.
        QVERIFY(QDir().rename(place.path() + "/card", place.path() + "/away"));
        const QVariantMap three = file("/n.txt", "\"1\"", 9);
        transfers->download(three);
        QTRY_COMPARE(last(), QString("failed"));
        QCOMPARE(transfers->data(transfers->index(transfers->count() - 1), Transfers::ErrorRole).toString(),
                 QString("cloudy-transfer-folder"));
        QVERIFY(!QFileInfo::exists(place.path() + "/card"));

        // Trying again uses the folder chosen since.
        QCOMPARE(transfers->setDownloadFolder(usual), QString());
        QVERIFY(!settings->store().contains("transfers/downloads"));
        transfers->retry(transfers->count() - 1);
        QTRY_COMPARE(last(), QString("done"));
        QCOMPARE(transfers->localFile(three), usual + "/Cloudy/u@127.0.0.1/n.txt");
        QCOMPARE(QFileInfo(transfers->localFile(three)).lastModified().toMSecsSinceEpoch() % 2000, 0LL); // FAT
    }
    void foreignFileStays()
    {
        const QString mine = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)
            + "/Cloudy/u@127.0.0.1/mine.txt";
        write(mine, "not from Cloudy");
        serve("server");
        const QVariantMap e = file("/mine.txt", "\"1\"", 6);
        transfers->download(e);
        QTRY_COMPARE(last(), QString("done"));
        QCOMPARE(content(mine), QByteArray("not from Cloudy"));
        QCOMPARE(content(transfers->localFile(e)), QByteArray("server"));
    }
    void versionsAreNotMixed()
    {
        const QString local = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)
            + "/Cloudy/u@127.0.0.1/v.txt";
        write(Transfers::partPath(local, "\"1\""), "old "); // the start of an older version
        serve("new text");
        const QVariantMap e = file("/v.txt", "\"2\"", 8);
        transfers->download(e);
        QTRY_COMPARE(last(), QString("done"));
        QCOMPARE(server.seen.first().header("Range"), QByteArray());
        QCOMPARE(content(transfers->localFile(e)), QByteArray("new text"));
    }
    void revokedPasswordIsSentOnce()
    {
        QSignalSpy unauthorized(client, &Client::unauthorized);
        server.answer = [](const FakeRequest &) { return FakeServer::reply("401 Unauthorized"); };
        for (int i = 0; i < 10; ++i) {
            const QString path = dir.path() + "/r" + QString::number(i);
            write(path, "x");
            transfers->upload(QUrl::fromLocalFile(path), "/");
        }
        QTRY_COMPARE(unauthorized.size(), 1);
        QTest::qWait(300);
        QCOMPARE(server.seen.size(), 1);
        QCOMPARE(transfers->openCount(), 10); // nothing is lost: it goes on after the next login
        QCOMPARE(transfers->problemCount(), 0);
        server.answer = [](const FakeRequest &r) { return FakeServer::reply(r.verb == "PUT" ? "201 Created" : "404 Not Found"); };
        client->setAccount(client->accountId(), server.address(), "u", "u", "new");
        QTRY_COMPARE(transfers->openCount(), 0);
        QCOMPARE(server.count("PUT"), 10);
    }
    void replacesOnlyWhatWasThere_data()
    {
        QTest::addColumn<bool>("changed");
        QTest::newRow("still the same") << false;
        QTest::newRow("changed meanwhile") << true;
    }
    void replacesOnlyWhatWasThere()
    {
        QFETCH(bool, changed);
        const QString path = dir.path() + "/large.bin";
        write(path, QByteArray(21 * 1024 * 1024, 'x'));
        server.answer = [this, changed](const FakeRequest &r) {
            if (r.verb == "PROPFIND")
                return FakeServer::listing(FakeServer::entry("/large.bin", changed && server.count("PUT") ? "\"2\"" : "\"1\"", 5));
            return FakeServer::reply("201 Created");
        };
        transfers->upload(QUrl::fromLocalFile(path), "/");
        QTRY_COMPARE(last(), QString("conflict"));
        transfers->resolve(transfers->count() - 1, "replace");
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString(changed ? "conflict" : "done"), 20000);
        QCOMPARE(server.count("PUT"), 3);
        QCOMPARE(server.count("MOVE"), changed ? 0 : 1);
    }
    void queueIsWrittenAtOnce()
    {
        settings->setWifiOnly(false);
        for (int i = 0; i < 50; ++i) {
            const QString path = dir.path() + "/q" + QString::number(i);
            write(path, "x");
            transfers->upload(QUrl::fromLocalFile(path), "/");
        }
        {
            QSqlDatabase other = QSqlDatabase::addDatabase("QSQLITE", "other");
            other.setDatabaseName(database());
            QVERIFY(other.open());
            const auto rows = [this, &other]() {
                QSqlQuery q(other);
                q.prepare("SELECT count(*) FROM transfers WHERE account = ?");
                q.addBindValue(client->accountId());
                return q.exec() && q.next() ? q.value(0).toInt() : -1;
            };
            QCOMPARE(rows(), 0);
            QCoreApplication::processEvents();
            QTRY_COMPARE(rows(), 50);
        }
        QSqlDatabase::removeDatabase("other");
        QTRY_COMPARE(transfers->openCount(), 0); // nothing left for the next test
    }
    void failedRequestsAreLogged()
    {
        ErrorLog log(dir.path() + "/errors.log");
        const auto logged = [&log]() { return log.entries().isEmpty() ? QString() : log.entries().first().mid(20); };
        const auto ask = [this](const QByteArray &verb, const QByteArray &answer) {
            server.answer = [answer](const FakeRequest &) { return answer; };
            bool done = false;
            client->send(verb, client->request(client->davUrl("/remote.php/dav/files/u/My letter.txt")), QByteArray(), this,
                         [&done](QNetworkReply *) { done = true; });
            QTRY_VERIFY(done);
        };
        ask("PROPFIND", FakeServer::reply("404 Not Found")); // only asked whether it is there
        ask("MKCOL", FakeServer::reply("405 Method Not Allowed"));
        ask("GET", FakeServer::reply("200 OK", "text"));
        QCOMPARE(logged(), QString());
        ask("DELETE", FakeServer::reply("423 Locked", "<d:error xmlns:d=\"DAV:\" xmlns:s=\"http://sabredav.org/ns\"><s:exception>"
            "OCA\\DAV\\Connector\\Sabre\\Exception\\FileLocked</s:exception><s:message>\"My letter.txt\" is locked</s:message></d:error>"));
        QCOMPARE(logged(), QString("DELETE dav/files: 423 FileLocked"));
        ask("GET", "HTTP/1.1 200 OK\r\nContent-Length: 50\r\n\r\nhalf");
        QVERIFY2(logged().startsWith("GET dav/files: connection error "), qPrintable(logged()));
        server.goAway();
        for (int i = 0; i < 2; ++i) {
            QNetworkReply *reply = Http::manager()->get(client->request(client->davUrl("/remote.php/dav/files/u/b")));
            QTRY_VERIFY(reply->isFinished());
            reply->deleteLater();
        }
        QVERIFY(server.comeBack());
        QVERIFY2(logged().startsWith("server not reached: connection error 1 (") && log.entries().size() == 3, qPrintable(logged()));
        server.answer = [](const FakeRequest &) { return QByteArray(); };
        QNetworkReply *late = Http::manager()->get(client->request(client->davUrl("/remote.php/dav/files/u/b")));
        QNetworkReply *given = Http::manager()->get(client->request(client->davUrl("/remote.php/dav/files/u/b")));
        given->abort();
        QVERIFY(!logged().contains("in time"));
        late->setProperty("timedOut", true);
        late->abort();
        QCOMPARE(logged(), QString("GET dav/files: no answer in time"));
        late->deleteLater();
        given->deleteLater();
        QTest::qWait(200); // what is still on its way belongs to this test
    }
    void manyChangesAreOneRefresh()
    {
        server.answer = [](const FakeRequest &) { return FakeServer::listing(FakeServer::entry("/a.jpg", "\"1\"", 5)); };
        FileModel media;
        media.setProperty("view", "media");
        QString shown;
        connect(&media, &FileModel::stateChanged, this, [&]() { shown += media.error(); });
        media.refresh();
        media.refresh(); // takes over from the first: no error
        QTRY_COMPARE(media.count(), 1);
        QCOMPARE(shown, QString());
        server.seen.clear();
        for (int i = 0; i < 30; ++i) {
            emit client->folderChanged("/Photos");
            QTest::qWait(10);
        }
        QTRY_COMPARE_WITH_TIMEOUT(server.count("SEARCH"), 1, 5000);
        QTest::qWait(200);
        QCOMPARE(server.count("SEARCH"), 1);
    }
    void viewerGetsTheImages()
    {
        const auto photo = [](const QByteArray &path, const QByteArray &mime) {
            QByteArray e = FakeServer::entry(path, "\"1\"", 5);
            return e.replace("<d:resourcetype/>", "<d:resourcetype/><d:getcontenttype>" + mime + "</d:getcontenttype>"
                             "<nc:has-preview xmlns:nc=\"http://nextcloud.org/ns\">true</nc:has-preview>");
        };
        server.answer = [photo](const FakeRequest &) {
            return FakeServer::listing(photo("/a.jpg", "image/jpeg") + photo("/b.mp4", "video/mp4")
                                       + FakeServer::entry("/c.txt", "\"1\"", 5) + photo("/d.png", "image/png"));
        };
        FileModel files;
        files.refresh();
        QTRY_COMPARE(files.count(), 4);
        QScopedPointer<QObject> owner(files.images());
        auto *images = qobject_cast<FileModel *>(owner.data());
        QCOMPARE(images->count(), 2);
        QCOMPARE(images->rowOf("/d.png"), 1);
        QCOMPARE(images->rowOf("/b.mp4"), -1);
        QCOMPARE(images->get(1).value("path").toString(), QString("/d.png"));
        // It stays as it is, whatever happens to the list it came from.
        settings->setSortDescending(true);
        emit client->folderChanged("/");
        QTest::qWait(300);
        QCOMPARE(images->count(), 2);
        QCOMPARE(images->rowOf("/d.png"), 1);
        settings->setSortDescending(false);
        QTRY_VERIFY(!files.busy());
    }
    void localFilesAreReported()
    {
        serve("hello");
        QSignalSpy spy(transfers, &Transfers::localFilesChanged);
        transfers->download(file("/one.txt", "\"1\"", 5));
        QTRY_COMPARE(last(), QString("done"));
        QCOMPARE(spy.count(), 1);
        QCOMPARE(transfers->localFiles().size(), 1);
        transfers->removeLocal("/one.txt");
        QCOMPARE(spy.count(), 2);
        QCOMPARE(transfers->localFiles().size(), 0);
    }
    void unreadableFileIsReported()
    {
        write(dir.path() + "/a #1 50%.txt", "x"); // a name that would break as an unescaped URL
        QVERIFY(transfers->upload(QUrl::fromLocalFile(dir.path() + "/a #1 50%.txt"), "/"));
        QCOMPARE(transfers->count(), 1);
        QVERIFY(!transfers->upload(QUrl::fromLocalFile(dir.path() + "/nothing"), "/"));
        QVERIFY(!transfers->upload(QUrl::fromLocalFile(dir.path()), "/")); // a folder
        QCOMPARE(transfers->count(), 1);
        QTRY_COMPARE(transfers->openCount(), 0);
    }
    void waitsUntilTheServerIsBack()
    {
        server.goAway();
        serve("content");
        transfers->pause = 5;
        for (const char *name : {"/1.txt", "/2.txt", "/3.txt"})
            transfers->download(file(name, "\"1\"", 7));
        QTest::qWait(1500); // more than five tries
        QCOMPARE(transfers->openCount(), 3);
        QCOMPARE(transfers->problemCount(), 0);
        QVERIFY(transfers->unreachable());
        QVERIFY(server.comeBack());
        QTRY_COMPARE_WITH_TIMEOUT(transfers->openCount(), 0, 10000); // by itself
        QCOMPARE(transfers->problemCount(), 0);
        QVERIFY(!transfers->unreachable());
    }
    void triesAtOnceAfterAChange()
    {
        server.goAway();
        serve("content");
        transfers->pause = 60000;
        transfers->download(file("/1.txt", "\"1\"", 7));
        QTRY_VERIFY(transfers->unreachable());
        QVERIFY(server.comeBack());
        settings->setWifiOnly(true);
        settings->setWifiOnly(false); // as good as the network that is back
        QTRY_COMPARE(last(), QString("done"));
    }
    void goesOnWhenAListArrives()
    {
        server.goAway();
        server.answer = [](const FakeRequest &r) {
            return r.verb == "PROPFIND" ? FakeServer::listing(QByteArray()) : FakeServer::reply("200 OK", "content");
        };
        transfers->pause = 60000;
        transfers->download(file("/1.txt", "\"1\"", 7));
        QTRY_VERIFY(transfers->unreachable());
        QVERIFY(server.comeBack());
        FileModel model;
        model.refresh(); // as when the user pulls down
        QTRY_COMPARE(last(), QString("done"));
    }
    void givesUpWhenItIsTheFile()
    {
        server.answer = [](const FakeRequest &r) { // takes the question, but never the file
            return r.verb == "PUT" ? QByteArray() : FakeServer::reply("404 Not Found");
        };
        transfers->pause = 5;
        write(dir.path() + "/never.txt", "x");
        transfers->upload(QUrl::fromLocalFile(dir.path() + "/never.txt"), "/");
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("failed"), 10000);
        QCOMPARE(server.count("PROPFIND"), 6);
    }
    void maintenanceIsNoFailure()
    {
        int n = 0;
        server.answer = [&n](const FakeRequest &) { // as Nextcloud 35 answers WebDAV
            return ++n <= 8 ? FakeServer::reply("503 Service Unavailable", "<d:error xmlns:d=\"DAV:\"><s:exception>"
                                                "OCA\\DAV\\Exception\\ServerMaintenanceMode</s:exception></d:error>")
                            : FakeServer::reply("200 OK", "content");
        };
        transfers->pause = 2;
        transfers->download(file("/m.txt", "\"1\"", 7));
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 10000);
        QCOMPARE(n, 9);
    }
    void onlyTheNewestFinishedStay()
    {
        QSqlQuery q(QSqlDatabase::database("transfers"));
        QVERIFY(q.exec("INSERT INTO transfers (account, upload, local, remote, size, state) VALUES "
                       "('many', 1, '/x', '/failed', 1, 'failed')"));
        for (int i = 1; i <= 120; ++i)
            QVERIFY(q.exec(QString("INSERT INTO transfers (account, upload, local, remote, size, state) VALUES "
                                   "('many', 1, '/x', '/%1', 1, 'done')").arg(i)));
        client->setAccount("many", server.address(), "u", "u", "secret");
        QCOMPARE(transfers->count(), 101);
        QCOMPARE(state(0), QString("failed")); // still to be looked at
        QCOMPARE(transfers->data(transfers->index(1), Transfers::RemoteRole).toString(), QString("/21"));
        QTRY_COMPARE(server.seen.size(), 3); // or the next test sees them
        transfers->removeAccount("many");
    }
    void textComesBackAsItWas_data()
    {
        QTest::addColumn<QByteArray>("data");
        QTest::addColumn<bool>("crlf");
        QTest::addColumn<bool>("editable");
        QTest::newRow("unix") << QByteArray("a\nb\n") << false << true;
        QTest::newRow("windows") << QByteArray("a\r\nb\r\n") << true << true;
        // The page sees that the editor changes these, and makes them read only.
        QTest::newRow("mixed") << QByteArray("a\r\nb\nc") << false << true;
        QTest::newRow("lone cr") << QByteArray("a\rb\r\n") << false << true;
        QTest::newRow("empty") << QByteArray() << false << true;
        QTest::newRow("not utf-8") << QByteArray("gr\xfc\xdf" "e") << false << false;
    }
    void textComesBackAsItWas()
    {
        QFETCH(QByteArray, data);
        QFETCH(bool, crlf);
        QFETCH(bool, editable);
        const QVariantMap read = Client::readText(data);
        QCOMPARE(read.value("crlf").toBool(), crlf);
        QCOMPARE(read.value("editable").toBool(), editable);
        if (!editable)
            return;
        QCOMPARE(read.value("text").toString().contains("\r\n"), !crlf && data.contains("\r\n"));
        server.answer = [](const FakeRequest &) { return FakeServer::reply("204 No Content"); };
        client->saveText(this, "/t.txt", "\"1\"", read.value("text").toString(), crlf, QJSValue());
        QTRY_COMPARE(server.count("PUT"), 1);
        QCOMPARE(server.seen.first().body, data);
        QCOMPARE(server.seen.first().header("If-Match"), QByteArray("\"1\""));
    }
    void moreInSpiteOfHiddenFiles()
    {
        server.answer = [](const FakeRequest &) {
            return FakeServer::listing(FakeServer::entry("/a.jpg", "\"1\"", 1) + FakeServer::entry("/.b.jpg", "\"2\"", 1)
                                       + FakeServer::entry("/c.jpg", "\"3\"", 1));
        };
        FileModel model;
        model.setProperty("view", "media");
        model.setProperty("limit", 3);
        model.refresh();
        QTRY_VERIFY(!model.busy());
        QCOMPARE(model.count(), 2);
        QVERIFY(model.more());
        model.setProperty("limit", 10);
        model.refresh(); // the very same answer: that was all
        QTRY_VERIFY(!model.busy());
        QVERIFY(!model.more());
    }
    void restoredFileShowsUp()
    {
        server.answer = [](const FakeRequest &r) {
            return r.verb == "MOVE" ? FakeServer::reply("201 Created") : FakeServer::listing(QByteArray());
        };
        FileModel folder;
        folder.setProperty("path", "/dir");
        folder.refresh();
        QTRY_VERIFY(!folder.busy());
        QCOMPARE(server.count("PROPFIND"), 1);
        client->restore(this, "/x.txt.d1", "/dir/x.txt", QJSValue());
        QTRY_COMPARE(server.count("PROPFIND"), 2);
    }
    void listComesBackWithTheServer()
    {
        server.goAway();
        server.answer = [](const FakeRequest &) { return FakeServer::listing(FakeServer::entry("/a.txt", "\"1\"", 1)); };
        FileModel model;
        model.refresh();
        QTRY_VERIFY(!model.busy());
        QVERIFY(!model.error().isEmpty());
        QVERIFY(server.comeBack());
        client->refreshInfo(); // as after some seconds or when the network changes
        QTRY_COMPARE(model.count(), 1);
        QVERIFY(model.error().isEmpty());
    }
    void talkPictureIsDrawable()
    {
        const QByteArray svg = "<?xml version=\"1.0\"?><svg width=\"512\" height=\"512\"><rect width=\"100%\" height=\"100%\"/>"
                               "<text x=\"50%\" y=\"330\">\xf0\x9f\x93\x9d 5%</text></svg>";
        server.answer = [svg](const FakeRequest &r) {
            return r.path.startsWith("/ocs") ? FakeServer::reply("200 OK", svg) : FakeServer::reply("404 Not Found");
        };
        ImageNetworkFactory factory;
        QScopedPointer<QNetworkAccessManager> network(factory.create(nullptr));
        const auto get = [&](const QString &path) {
            QNetworkReply *reply = network->get(QNetworkRequest(QUrl(server.address() + path)));
            QSignalSpy done(reply, &QNetworkReply::finished);
            done.wait();
            return reply;
        };
        QNetworkReply *reply = get("/ocs/v2.php/apps/spreed/api/v1/room/abc/avatar");
        QCOMPARE(reply->error(), QNetworkReply::NoError);
        QCOMPARE(reply->readAll(), QByteArray("<?xml version=\"1.0\"?><svg width=\"512\" height=\"512\"><rect width=\"512\" "
                                              "height=\"512\"/><text x=\"256\" y=\"330\">\xf0\x9f\x93\x9d 5%</text></svg>"));
        QCOMPARE(get("/index.php/apps/spreed/none")->error(), QNetworkReply::ContentNotFoundError);
        QCOMPARE(ImageNetworkFactory::withoutPercent("\x89PNG =\"5%\""), QByteArray("\x89PNG =\"5%\""));
    }
    void asksAboutTheServerLater()
    {
        const QString address = server.address();
        server.goAway();
        server.answer = [](const FakeRequest &) {
            return FakeServer::reply("200 OK", "{\"ocs\":{\"data\":{\"capabilities\":{\"files\":{}}}}}");
        };
        client->infoPause = 100;
        client->setAccount("later", address, "u", "u", "secret");
        QTest::qWait(300);
        QVERIFY(client->capabilities().isEmpty());
        QVERIFY(server.comeBack());
        QTRY_VERIFY(!client->capabilities().isEmpty());
        QTest::qWait(400);
        QCOMPARE(server.seen.size(), 3); // and then no more
        client->infoPause = 30000;
    }
    void newPhotoIsNoticed()
    {
        server.answer = [](const FakeRequest &r) {
            return FakeServer::reply(r.verb == "PROPFIND" ? "404 Not Found" : "201 Created");
        };
        const QString camera = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation) + "/Camera";
        write(camera + "/old.jpg", "old");
        QTest::qWait(1100); // some file systems count whole seconds
        AutoUpload upload(client, settings, transfers);
        upload.settle = 300;
        upload.cards = dir.path() + "/cards";
        QVERIFY(QDir().mkpath(upload.cards + "/user/CARD/Videos/Camera"));
        upload.change("camera", "on", true);
        QTest::qWait(1100);
        QCOMPARE(transfers->count(), 0); // taken before it was switched on
        write(camera + "/new.jpg", "new");
        QTRY_COMPARE_WITH_TIMEOUT(transfers->count(), 1, 5000); // without waiting for a timer of minutes
        QTRY_COMPARE(last(), QString("done"));
        QTest::qWait(1500);
        QCOMPARE(transfers->count(), 1); // once
        write(upload.cards + "/user/CARD/Videos/Camera/new.mp4", "new");
        QTRY_COMPARE_WITH_TIMEOUT(transfers->count(), 2, 5000);
        QTRY_COMPARE(last(), QString("done"));
        upload.change("camera", "on", false);
        QDir(camera).removeRecursively();
    }
    void logoutCleansUp()
    {
        const QByteArray list = QString("[{\"id\":\"one\",\"server\":\"%1\",\"user\":\"u\",\"name\":\"U\"},"
                                        "{\"id\":\"two\",\"server\":\"%1\",\"user\":\"v\",\"name\":\"V\"}]")
                                    .arg(server.address()).toUtf8();
        settings->store().setValue("accounts/list", list);
        settings->store().setValue("accounts/current", "one");
        FakeSecrets::stored = {{"one", "{\"login\":\"u\",\"password\":\"p1\"}"}, {"two", "{\"login\":\"v\",\"password\":\"p2\"}"}};
        const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        write(cache + "/lists/one/x", "x");
        write(cache + "/lists/two/x", "x");
        write(cache + "/previews/data7/1/x.d", "x");
        // "two" has begun a download.
        transfers->pause = 60000;
        server.answer = [](const FakeRequest &) { return QByteArray("HTTP/1.1 200 OK\r\nContent-Length: 9\r\n\r\nabc"); };
        client->setAccount("two", server.address(), "v", "v", "p2");
        const QVariantMap begun = file("/b.bin", "\"1\"", 9);
        transfers->download(begun);
        const QString part = Transfers::partPath(QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)
                                                 + "/Cloudy/v@127.0.0.1/b.bin", "\"1\"");
        QTRY_COMPARE(content(part), QByteArray("abc"));
        QTRY_COMPARE(last(), QString("waiting"));
        settings->store().setValue("autoupload-one/enabled", true);
        settings->store().setValue("autoupload-two/enabled", true);
        server.answer = [](const FakeRequest &) { return FakeServer::reply("404 Not Found"); };
        client->setAccount(QString(), QString(), QString(), QString(), QString());
        server.seen.clear();

        Accounts accounts(client, settings);
        connect(&accounts, &Accounts::removed, transfers, &Transfers::removeAccount); // as in main.cpp
        accounts.start();
        QTRY_COMPARE(accounts.state(), QString("ready"));
        QTRY_COMPARE(server.seen.size(), 3);
        server.seen.clear();

        accounts.remove("two"); // not the current one
        QTRY_COMPARE(server.count("DELETE"), 1);
        QCOMPARE(server.seen.first().path, QByteArray("/ocs/v2.php/core/apppassword"));
        QCOMPARE(server.seen.first().header("Authorization"), QByteArray("Basic ") + QByteArray("v:p2").toBase64());
        QCOMPARE(QStringList(FakeSecrets::stored.keys()), QStringList{"one"});
        QVERIFY(!QFile::exists(cache + "/lists/two") && QFile::exists(cache + "/lists/one/x"));
        QVERIFY(!QFile::exists(cache + "/previews/data7/1/x.d") && QFile::exists(cache + "/previews/data7/1"));
        QCOMPARE(accounts.state(), QString("ready"));

        QVERIFY(!QFile::exists(part));
        QVERIFY(settings->store().contains("autoupload-one/enabled") && !settings->store().contains("autoupload-two/enabled"));
        QSqlQuery q("SELECT COUNT(*) FROM transfers WHERE account = 'two'", QSqlDatabase::database("transfers"));
        QVERIFY(q.next() && q.value(0).toInt() == 0);
        q.finish();

        accounts.remove("one");
        QTRY_COMPARE(server.count("DELETE"), 2);
        QCOMPARE(server.seen.last().header("Authorization"), QByteArray("Basic ") + QByteArray("u:p1").toBase64());
        QVERIFY(FakeSecrets::stored.isEmpty());
        QCOMPARE(accounts.state(), QString("none"));
    }
};

#endif
