// SPDX-License-Identifier: GPL-3.0-only
// Transfers, lists and accounts against the fake server.
#ifndef CLOUDY_TST_OFFLINE_H
#define CLOUDY_TST_OFFLINE_H

#include <QtTest>

#include <QSqlDatabase>
#include <QSqlQuery>

#include "accounts.h"
#include "autoupload.h"
#include "client.h"
#include "fake_secretstore.h"
#include "fake_server.h"
#include "filemodel.h"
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
        upload.setEnabled(true);
        QTest::qWait(1100);
        QCOMPARE(transfers->count(), 0); // taken before it was switched on
        write(camera + "/new.jpg", "new");
        QTRY_COMPARE_WITH_TIMEOUT(transfers->count(), 1, 5000); // without waiting for a timer of minutes
        QTRY_COMPARE(last(), QString("done"));
        QTest::qWait(1500);
        QCOMPARE(transfers->count(), 1); // once
        upload.setEnabled(false);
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
        Accounts accounts(client, settings);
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

        accounts.remove("one");
        QTRY_COMPARE(server.count("DELETE"), 2);
        QCOMPARE(server.seen.last().header("Authorization"), QByteArray("Basic ") + QByteArray("u:p1").toBase64());
        QVERIFY(FakeSecrets::stored.isEmpty());
        QCOMPARE(accounts.state(), QString("none"));
    }
};

#endif
