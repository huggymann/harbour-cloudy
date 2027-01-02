// SPDX-License-Identifier: GPL-3.0-only
// Synchronised folders, rules for automatic upload, and certificates, against small servers in
// memory. Runs as a process of its own ("sync"): scripts/test.sh.
#ifndef CLOUDY_TST_SYNC_H
#define CLOUDY_TST_SYNC_H

#include <utime.h>

#include <QtTest>

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSslCertificate>
#include <QSslKey>
#include <QSslSocket>

#include "accounts.h"
#include "autoupload.h"
#include "client.h"
#include "fake_secretstore.h"
#include "fake_server.h"
#include "foldersync.h"
#include "http.h"
#include "network.h"
#include "settings.h"
#include "transfers.h"

// Files and folders with ETags that change up to the root, as on a Nextcloud.
class FakeCloud
{
public:
    struct Node { bool dir; QByteArray data; qint64 mtime; int etag; };
    QMap<QString, Node> nodes{{"/", {true, {}, 0, 1}}};
    int clock = 1;
    QStringList fail; // paths that answer with 500

    void touch(const QString &path)
    {
        ++clock;
        for (QString p = path;; p = Dav::parentPath(p)) {
            if (nodes.contains(p))
                nodes[p].etag = clock;
            if (p == "/")
                return;
        }
    }
    void mkdir(const QString &path) { nodes[path] = {true, {}, 0, 0}; touch(path); }
    void put(const QString &path, const QByteArray &data, qint64 mtime = 1700000000)
    {
        nodes[path] = {false, data, mtime, 0};
        touch(path);
    }
    void remove(const QString &path)
    {
        for (const QString &p : nodes.keys()) {
            if (p == path || p.startsWith(path + '/'))
                nodes.remove(p);
        }
        touch(Dav::parentPath(path));
    }
    QByteArray data(const QString &path) const { return nodes.contains(path) ? nodes[path].data : QByteArray("(none)"); }
    QByteArray etag(const QString &path) const { return "\"" + QByteArray::number(nodes[path].etag) + "\""; }
    QByteArray xml(const QString &path) const
    {
        const Node &n = nodes[path];
        return "<d:response><d:href>/remote.php/dav/files/u" + Dav::encodePath(path) + "</d:href><d:propstat><d:prop><d:getetag>"
            + etag(path).replace("\"", "&quot;") + "</d:getetag><d:getlastmodified>"
            + QLocale::c().toString(QDateTime::fromMSecsSinceEpoch(n.mtime * 1000, Qt::UTC), "ddd, dd MMM yyyy hh:mm:ss 'GMT'").toLatin1()
            + "</d:getlastmodified>" + (n.dir ? QByteArray("<d:resourcetype><d:collection/></d:resourcetype>")
                                              : "<d:resourcetype/><d:getcontentlength>" + QByteArray::number(n.data.size()) + "</d:getcontentlength>")
            + "</d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response>";
    }
    QByteArray answer(const FakeRequest &r)
    {
        QString path = QUrl::fromPercentEncoding(r.path);
        if (!path.startsWith("/remote.php/dav/files/u"))
            return FakeServer::reply("404 Not Found");
        path = path.mid(23);
        if (path.size() > 1 && path.endsWith('/'))
            path.chop(1);
        if (path.isEmpty())
            path = "/";
        const bool there = nodes.contains(path);
        if (fail.contains(path))
            return FakeServer::reply("500 Internal Server Error");
        if (r.verb == "MKCOL") {
            if (there)
                return FakeServer::reply("405 Method Not Allowed");
            if (!nodes.contains(Dav::parentPath(path)))
                return FakeServer::reply("409 Conflict");
            mkdir(path);
            return FakeServer::reply("201 Created");
        }
        if (r.verb == "PUT") {
            if (!nodes.contains(Dav::parentPath(path)))
                return FakeServer::reply("409 Conflict");
            if ((r.header("If-None-Match") == "*" && there)
                || (!r.header("If-Match").isEmpty() && (!there || r.header("If-Match") != etag(path))))
                return FakeServer::reply("412 Precondition Failed");
            put(path, r.body, r.header("X-OC-Mtime").toLongLong());
            return FakeServer::reply("201 Created", QByteArray(), "OC-ETag: " + etag(path) + "\r\n");
        }
        if (!there)
            return FakeServer::reply("404 Not Found");
        if (!r.header("If-Match").isEmpty() && r.header("If-Match") != etag(path))
            return FakeServer::reply("412 Precondition Failed");
        if (r.verb == "GET")
            return FakeServer::reply("200 OK", nodes[path].data, "Last-Modified: "
                + QLocale::c().toString(QDateTime::fromMSecsSinceEpoch(nodes[path].mtime * 1000, Qt::UTC), "ddd, dd MMM yyyy hh:mm:ss 'GMT'").toLatin1() + "\r\n");
        if (r.verb == "DELETE") {
            remove(path);
            return FakeServer::reply("204 No Content");
        }
        QByteArray all = xml(path);
        for (const QString &p : nodes.keys()) {
            if (r.header("Depth") == "1" && p != "/" && Dav::parentPath(p) == path)
                all += xml(p);
        }
        return FakeServer::listing(all);
    }
};

// HTTPS with a certificate nobody vouches for, for another name.
class TlsServer : public QTcpServer
{
public:
    QSslCertificate certificate;
    QSslKey key;
    QByteArray received() { QMutexLocker lock(&mutex); return seen; }

protected:
    void incomingConnection(qintptr handle) override
    {
        auto *socket = new QSslSocket(this);
        socket->setSocketDescriptor(handle);
        socket->setLocalCertificate(certificate);
        socket->setPrivateKey(key);
        connect(socket, &QSslSocket::readyRead, this, [this, socket]() {
            { QMutexLocker lock(&mutex); seen += socket->readAll(); }
            socket->write(FakeServer::reply("200 OK", "{\"installed\":true}"));
            socket->disconnectFromHost();
        });
        connect(socket, &QSslSocket::disconnected, socket, &QObject::deleteLater);
        socket->startServerEncryption();
    }

private:
    QMutex mutex;
    QByteArray seen;
};

// Runs it in a thread of its own. Qt has one lock for all handshakes: the client's holds it while it
// asks the main thread something, so a server's handshake there would wait for ever.
class TlsThread : public QThread
{
public:
    TlsServer *tls = new TlsServer;
    quint16 port = 0;
    void listen()
    {
        tls->moveToThread(this);
        connect(this, &QThread::finished, tls, &QObject::deleteLater);
        connect(this, &QThread::started, tls, [this]() {
            if (tls->listen(QHostAddress::LocalHost))
                port = tls->serverPort();
            ready.release();
        });
        start();
        ready.acquire();
    }
    ~TlsThread()
    {
        if (!isRunning()) {
            delete tls;
            return;
        }
        quit();
        wait();
    }

private:
    QSemaphore ready;
};

Q_DECLARE_METATYPE(SyncFiles)

class TestSync : public QObject
{
    Q_OBJECT

    FakeServer server;
    FakeCloud cloud;
    Client *client;
    Settings *settings;
    Network *network;
    Transfers *transfers;
    FolderSync *sync;
    QTemporaryDir home;
    QString local;
    int id = 0;

    static QByteArray read(const QString &path)
    {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(none)");
    }
    // Written a while ago, or it would count as still being written.
    static void write(const QString &path, const QByteArray &data, int age = 100)
    {
        QDir().mkpath(QFileInfo(path).path());
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(data) == data.size());
        f.close();
        struct utimbuf times;
        times.actime = times.modtime = time(nullptr) - age;
        QCOMPARE(utime(QFile::encodeName(path).constData(), &times), 0);
    }
    QVariantMap folder() { return sync->folders().value(0).toMap(); }
    bool run() // one comparison with everything it leads to
    {
        sync->sync();
        return idle();
    }
    bool idle()
    {
        for (int i = 0; i < 500 && folder()["busy"].toBool(); ++i)
            QTest::qWait(20);
        return !folder()["busy"].toBool();
    }
    void begin(bool both)
    {
        QCOMPARE(sync->add("/Docs", local, both), QString());
        id = folder()["id"].toInt();
        QVERIFY(idle());
        QCOMPARE(folder()["error"].toString(), QString());
    }
    static SyncFile file(const char *etag, int size, int mtime) { return {QString::fromLatin1(etag), size, mtime}; }
    static QString text(const SyncPlan &p)
    {
        QStringList l;
        const auto add = [&l](const char *name, const QStringList &paths) {
            if (!paths.isEmpty())
                l << QString(name) + "=" + paths.join(',');
        };
        add("adopt", p.adopt.keys());
        add("forget", p.forget);
        add("down", p.down);
        add("up", p.up);
        add("goneThere", p.goneThere);
        add("goneHere", p.goneHere);
        if (p.problems)
            l << "problems";
        if (p.later)
            l << "later";
        return l.join(' ');
    }

private slots:
    void initTestCase()
    {
        QVERIFY(server.listen(QHostAddress::LocalHost));
        client = new Client(this);
        settings = new Settings(this);
        network = new Network(this);
        transfers = new Transfers(client, settings, network, this);
        sync = new FolderSync(client, transfers, this);
    }
    void init()
    {
        static int n = 0;
        cloud = FakeCloud();
        cloud.mkdir("/Docs");
        server.answer = [this](const FakeRequest &r) { return cloud.answer(r); };
        server.seen.clear();
        local = home.path() + "/Documents/Docs" + QString::number(++n);
        client->setAccount("sync" + QString::number(n), server.address(), "u", "u", "secret");
        QTRY_COMPARE(server.seen.size(), 3);
        server.seen.clear();
    }

    void plans_data()
    {
        QTest::addColumn<SyncFiles>("before");
        QTest::addColumn<SyncFiles>("server");
        QTest::addColumn<SyncFiles>("phone");
        QTest::addColumn<QString>("both");
        QTest::addColumn<QString>("down");
        const SyncFiles none, b{{"a", file("1", 5, 50)}}, s2{{"a", file("2", 6, 60)}}, p{{"a", file("", 5, 50)}}, p2{{"a", file("", 7, 70)}};
        QTest::newRow("in step") << b << b << p << "" << "";
        QTest::newRow("new there") << none << b << none << "down=a" << "down=a";
        QTest::newRow("new here") << none << none << p << "up=a" << "";
        QTest::newRow("same on both") << none << b << p << "adopt=a" << "adopt=a";
        QTest::newRow("different on both") << none << s2 << p << "down=a" << "down=a";
        QTest::newRow("changed there") << b << s2 << p << "down=a" << "down=a";
        QTest::newRow("changed here") << b << b << p2 << "up=a" << "";
        QTest::newRow("changed on both") << b << s2 << p2 << "down=a" << "down=a";
        QTest::newRow("only the etag") << b << SyncFiles{{"a", file("3", 5, 50)}} << p << "adopt=a" << "adopt=a";
        QTest::newRow("deleted there") << b << none << p << "goneThere=a" << "goneThere=a";
        QTest::newRow("deleted there, changed here") << b << none << p2 << "up=a" << "forget=a";
        QTest::newRow("deleted here") << b << b << none << "goneHere=a" << "";
        QTest::newRow("deleted here, changed there") << b << s2 << none << "down=a" << "down=a";
        QTest::newRow("deleted on both") << b << none << none << "forget=a" << "forget=a";
        QTest::newRow("being written") << none << none << SyncFiles{{"a", file("", 5, 150)}} << "later" << "";
        QTest::newRow("folder there") << none << SyncFiles{{"a/x", file("1", 5, 50)}} << p << "problems problems" << "problems";
        QTest::newRow("folder here") << none << b << SyncFiles{{"a/x", file("", 5, 50)}} << "problems problems" << "problems";
        QTest::newRow("similar name") << none << SyncFiles{{"a-b", file("1", 5, 50)}} << p << "down=a-b up=a" << "down=a-b";
    }
    void plans()
    {
        QFETCH(SyncFiles, before);
        QFETCH(SyncFiles, server);
        QFETCH(SyncFiles, phone);
        QFETCH(QString, both);
        QFETCH(QString, down);
        const SyncPlan two = SyncPlan::make(before, server, phone, true, 100);
        const SyncPlan one = SyncPlan::make(before, server, phone, false, 100);
        if (both.startsWith("problems")) {
            QCOMPARE(two.problems, 2); // both files wait
            QVERIFY(two.down.isEmpty() && two.up.isEmpty());
            QCOMPARE(one.problems, 1);
            return;
        }
        QCOMPARE(text(two), both);
        QCOMPARE(text(one), down);
    }

    void bothWays()
    {
        cloud.mkdir(QString::fromUtf8("/Docs/Ü #1"));
        cloud.put(QString::fromUtf8("/Docs/Ü #1/a%.txt"), "from the server");
        cloud.put("/Docs/empty", "");
        cloud.put("/Docs/.hidden", "x");
        write(local + "/new/deep/b.txt", "from the phone");
        begin(true);
        QCOMPARE(read(local + QString::fromUtf8("/Ü #1/a%.txt")), QByteArray("from the server"));
        QCOMPARE(QFileInfo(local + QString::fromUtf8("/Ü #1/a%.txt")).lastModified().toMSecsSinceEpoch() / 1000, qint64(1700000000));
        QCOMPARE(read(local + "/empty"), QByteArray());
        QVERIFY(!QFile::exists(local + "/.hidden"));
        QCOMPARE(cloud.data("/Docs/new/deep/b.txt"), QByteArray("from the phone"));
        QCOMPARE(transfers->count(), 0); // nothing left in the list

        server.seen.clear();
        QVERIFY(run()); // nothing changed: one question is enough
        QCOMPARE(server.seen.size(), 1);

        write(local + "/new/deep/b.txt", "changed on the phone", 50);
        cloud.put(QString::fromUtf8("/Docs/Ü #1/a%.txt"), "changed on the server", 1700000100);
        server.seen.clear();
        QVERIFY(run());
        QCOMPARE(cloud.data("/Docs/new/deep/b.txt"), QByteArray("changed on the phone"));
        QCOMPARE(read(local + QString::fromUtf8("/Ü #1/a%.txt")), QByteArray("changed on the server"));
        QCOMPARE(server.count("PUT"), 1);
        QCOMPARE(server.count("GET"), 1);
        QVERIFY(folder()["last"].toDateTime().isValid());
    }
    void changedOnBothKeepsBoth()
    {
        cloud.put("/Docs/a.txt", "one");
        begin(true);
        cloud.put("/Docs/a.txt", "server's words", 1700000100);
        write(local + "/a.txt", "my words");
        QVERIFY(run());
        QCOMPARE(read(local + "/a.txt"), QByteArray("server's words"));
        QCOMPARE(read(local + "/a (phone).txt"), QByteArray("my words"));
        QCOMPARE(cloud.data("/Docs/a (phone).txt"), QByteArray("my words")); // and on the server as well
        QCOMPARE(cloud.data("/Docs/a.txt"), QByteArray("server's words"));
        QCOMPARE(folder()["kept"].toInt(), 1);
    }
    void sameContentIsNoConflict()
    {
        cloud.put("/Docs/a.txt", "the same");
        write(local + "/a.txt", "the same"); // copied by cable, with another time
        begin(true);
        QCOMPARE(QDir(local).entryList(QDir::Files | QDir::Hidden), QStringList{"a.txt"});
        QCOMPARE(server.count("PUT"), 0);
        QCOMPARE(folder()["kept"].toInt(), 0);
    }
    void editedDuringTheDownload()
    {
        cloud.put("/Docs/a.txt", "one");
        begin(true);
        cloud.put("/Docs/a.txt", "two", 1700000100);
        server.answer = [this](const FakeRequest &r) {
            if (r.verb == "GET")
                write(local + "/a.txt", "typed just now");
            return cloud.answer(r);
        };
        QVERIFY(run());
        QCOMPARE(read(local + "/a.txt"), QByteArray("two"));
        QCOMPARE(read(local + "/a (phone).txt"), QByteArray("typed just now"));
    }
    void changedOnTheServerDuringTheUpload()
    {
        cloud.put("/Docs/a.txt", "one");
        begin(true);
        write(local + "/a.txt", "from the phone");
        bool once = true;
        server.answer = [this, &once](const FakeRequest &r) {
            if (r.verb == "PUT" && once) {
                once = false;
                cloud.put("/Docs/a.txt", "from someone else", 1700000200);
            }
            return cloud.answer(r);
        };
        QVERIFY(run());
        QCOMPARE(cloud.data("/Docs/a.txt"), QByteArray("from someone else"));
        QCOMPARE(cloud.data("/Docs/a (phone).txt"), QByteArray("from the phone"));
        QCOMPARE(read(local + "/a (phone).txt"), QByteArray("from the phone"));
    }
    void deletingAsksFirst()
    {
        for (const char *name : {"here", "there", "stay"})
            cloud.put(QString("/Docs/") + name, name);
        cloud.mkdir("/Docs/sub");
        cloud.put("/Docs/sub/there", "x");
        begin(true);
        QVERIFY(QFile::remove(local + "/here"));
        cloud.remove("/Docs/there");
        cloud.remove("/Docs/sub");
        QVERIFY(run());
        QCOMPARE(folder()["gone"].toInt(), 3);
        QVERIFY(QFile::exists(local + "/there") && cloud.nodes.contains("/Docs/here")); // not yet
        QCOMPARE(server.count("DELETE"), 0);
        QCOMPARE(sync->deletions(id).size(), 3);

        write(local + "/there", "changed after all"); // no longer what the list shows
        sync->decide(id, true);
        QVERIFY(folder()["busy"].toBool()); // from the first deletion to the end of the run after it
        QVERIFY(idle());
        QVERIFY(!cloud.nodes.contains("/Docs/here"));
        QVERIFY(!QFile::exists(local + "/sub"));
        QCOMPARE(read(local + "/there"), QByteArray("changed after all"));
        QCOMPARE(cloud.data("/Docs/there"), QByteArray("changed after all"));
        QCOMPARE(read(local + "/stay"), QByteArray("stay"));
        QCOMPARE(folder()["gone"].toInt(), 0);
    }
    void deletedFilesComeBack()
    {
        cloud.put("/Docs/here", "1");
        cloud.put("/Docs/there", "2");
        begin(true);
        QVERIFY(QFile::remove(local + "/here"));
        cloud.remove("/Docs/there");
        QVERIFY(run());
        QCOMPARE(folder()["gone"].toInt(), 2);
        sync->decide(id, false);
        QVERIFY(idle());
        QCOMPARE(read(local + "/here"), QByteArray("1"));
        QCOMPARE(cloud.data("/Docs/there"), QByteArray("2"));
    }
    // The server's folder is unchanged, so it isn't listed again: its files come from the database.
    void deletedFileComesBackFromAnUnchangedFolder()
    {
        cloud.mkdir("/Docs/sub");
        cloud.put("/Docs/sub/a", "1");
        begin(true);
        QVERIFY(run()); // everything in step: the folders' ETags are remembered
        QVERIFY(QFile::remove(local + "/sub/a"));
        QVERIFY(run());
        QCOMPARE(folder()["gone"].toInt(), 1);
        sync->decide(id, false);
        QVERIFY(idle());
        QCOMPARE(read(local + "/sub/a"), QByteArray("1"));
        QCOMPARE(cloud.data("/Docs/sub/a"), QByteArray("1"));
    }
    void fromTheServerOnly()
    {
        cloud.put("/Docs/a", "1");
        cloud.put("/Docs/b", "2");
        begin(false);
        write(local + "/mine", "mine");
        write(local + "/a", "edited");
        QVERIFY(QFile::remove(local + "/b"));
        QVERIFY(run());
        QVERIFY(run());
        QCOMPARE(read(local + "/a"), QByteArray("edited"));
        QVERIFY(!QFile::exists(local + "/b")); // deleted to save space
        QCOMPARE(server.count("PUT") + server.count("DELETE") + server.count("MKCOL"), 0);
        cloud.put("/Docs/a", "newer", 1700000300);
        QVERIFY(run());
        QCOMPARE(read(local + "/a"), QByteArray("newer"));
        QCOMPARE(read(local + "/a (phone)"), QByteArray("edited"));
        QCOMPARE(server.count("PUT"), 0);
    }
    void incompleteListChangesNothing_data()
    {
        QTest::addColumn<QString>("what");
        for (const char *what : {"error", "cut off", "folder gone", "card gone"})
            QTest::newRow(what) << what;
    }
    void incompleteListChangesNothing()
    {
        QFETCH(QString, what);
        cloud.mkdir("/Docs/sub");
        cloud.put("/Docs/sub/a", "1");
        cloud.put("/Docs/b", "2");
        begin(true);
        cloud.touch("/Docs/sub");
        if (what == "error")
            cloud.fail << "/Docs/sub";
        else if (what == "folder gone")
            cloud.remove("/Docs");
        else if (what == "card gone")
            QVERIFY(QDir().rename(local, local + "-away"));
        else
            server.answer = [this](const FakeRequest &r) {
                QByteArray a = cloud.answer(r);
                if (r.verb == "PROPFIND")
                    a = FakeServer::reply("207 Multi-Status", a.mid(a.indexOf("\r\n\r\n") + 4).left(300));
                return a;
            };
        server.seen.clear();
        QVERIFY(run());
        QVERIFY(!folder()["error"].toString().isEmpty());
        QCOMPARE(folder()["gone"].toInt(), 0);
        QCOMPARE(server.count("DELETE") + server.count("PUT") + server.count("MKCOL"), 0);
        if (what == "card gone") {
            QVERIFY(!QFile::exists(local)); // not made anew either
            QVERIFY(QDir().rename(local + "-away", local));
        }
        QCOMPARE(read(local + "/sub/a"), QByteArray("1"));
    }
    void linksAreLeftAlone()
    {
        const QString outside = home.path() + "/outside";
        write(outside + "/secret", "private");
        QDir().mkpath(local);
        QVERIFY(QFile::link(outside, local + "/link"));
        QVERIFY(QFile::link(outside + "/secret", local + "/l.txt"));
        cloud.mkdir("/Docs/link");
        cloud.put("/Docs/link/secret", "overwritten?");
        cloud.put("/Docs/l.txt", "overwritten?");
        QCOMPARE(sync->add("/Docs", local, true), QString());
        QVERIFY(idle());
        QCOMPARE(read(outside + "/secret"), QByteArray("private"));
        QCOMPARE(server.count("PUT"), 0);
        QCOMPARE(QDir(outside).entryList(QDir::Files | QDir::Hidden), QStringList{"secret"});
    }
    void onlySensibleFolders()
    {
        QVERIFY(!sync->add("/Docs", QDir::homePath(), true).isEmpty());
        QVERIFY(!sync->add("/Docs", "/", true).isEmpty());
        QVERIFY(!sync->add("/Docs", QStandardPaths::writableLocation(QStandardPaths::DownloadLocation), true).isEmpty());
        begin(true);
        QVERIFY(!sync->add("/Other", local + "/inside", true).isEmpty());
        QVERIFY(!sync->add("/Other", QFileInfo(local).path(), true).isEmpty());
        QVERIFY(!sync->add("/Docs/sub", local + "-2", true).isEmpty());
        QVERIFY(!sync->add("/", local + "-2", true).isEmpty());
        QCOMPARE(sync->folders().size(), 1);
    }
    void downloadsStayOutOfSynchronisedFolders()
    {
        begin(true);
        const QString usual = transfers->downloadFolder(), above = QFileInfo(local).path();
        QVERIFY(QDir().mkpath(local + "/inside"));
        QVERIFY(!transfers->setDownloadFolder(local).isEmpty());
        QVERIFY(!transfers->setDownloadFolder(local + "/inside").isEmpty());
        QCOMPARE(transfers->downloadFolder(), usual);

        const QString chosen = above + "/chosen";
        QVERIFY(QDir().mkpath(chosen));
        QCOMPARE(transfers->setDownloadFolder(chosen), QString());
        for (const QString &no : {chosen, chosen + "/Cloudy", chosen + "/Cloudy/u@host", chosen + "/Cloudy/u@host/sub"})
            QVERIFY2(!sync->add("/Other", no, true).isEmpty(), qPrintable(no));
        QVERIFY(!Transfers::downloadsMeet(chosen, chosen + "/Cloudy/Photos")); // what is suggested for Documents
        QVERIFY(!Transfers::downloadsMeet(chosen, chosen + "/Cloudy-2"));
        QCOMPARE(transfers->setDownloadFolder(usual), QString());
    }
    void endingItKeepsAllFiles()
    {
        cloud.put("/Docs/a", "1");
        begin(true);
        sync->remove(id);
        QCOMPARE(sync->folders().size(), 0);
        QTest::qWait(200);
        QCOMPARE(read(local + "/a"), QByteArray("1"));
        QCOMPARE(cloud.data("/Docs/a"), QByteArray("1"));
    }
    void opensTheSynchronisedCopy()
    {
        cloud.put("/Docs/a.txt", "1");
        begin(true);
        const QVariantMap entry{{"path", "/Docs/a.txt"}, {"etag", QString(cloud.etag("/Docs/a.txt"))}, {"isDir", false}, {"size", 1}};
        QCOMPARE(transfers->localFile(entry), local + "/a.txt");
        QVERIFY(transfers->isSynced(entry));
        QVERIFY(!transfers->isSynced({{"path", "/Docs/a.txt"}, {"etag", "\"old\""}}));
    }
    void manyFiles()
    {
        for (int i = 0; i < 150; ++i)
            cloud.put("/Docs/" + QString::number(i), QByteArray::number(i));
        begin(true);
        QCOMPARE(QDir(local).entryList(QDir::Files).size(), 150);
        QCOMPARE(server.count("GET"), 150);
    }

    void photosGoIntoFoldersByDate()
    {
        QCOMPARE(AutoUpload::targetFor("/", "year", QDateTime(QDate(2026, 3, 1))), QString("/2026"));
        const QString source = home.path() + "/Pictures/Screens";
        write(source + "/old.png", "old", 400 * 86400);
        write(source + "/older.png", "older", 800 * 86400);
        AutoUpload upload(client, settings, transfers);
        upload.settle = 300;
        QCOMPARE(upload.rules().size(), 1); // the camera
        const QString rule = upload.add(source);
        QVERIFY(!rule.isEmpty());
        QCOMPARE(upload.add(source + "/"), QString()); // once is enough
        upload.change(rule, "target", "/Photos/Phone");
        upload.change(rule, "dates", "month");
        QVERIFY(!upload.enabled());
        upload.change(rule, "on", true);
        QVERIFY(upload.enabled());
        QTest::qWait(1200);
        QCOMPARE(server.count("PUT"), 0); // older ones only when asked
        QCOMPARE(upload.older(rule)["count"].toInt(), 2);
        QCOMPARE(upload.waiting(), 0); // not wanted yet
        const auto folderOf = [](const QString &path) {
            return "/Photos/Phone/" + QFileInfo(path).lastModified().toString("yyyy/MM/") + QFileInfo(path).fileName();
        };
        write(source + "/new.png", "new", 0);
        QTRY_COMPARE_WITH_TIMEOUT(cloud.data(folderOf(source + "/new.png")), QByteArray("new"), 8000);
        QCOMPARE(server.count("PUT"), 1);
        upload.uploadOlder(rule);
        QTRY_COMPARE_WITH_TIMEOUT(cloud.data(folderOf(source + "/old.png")), QByteArray("old"), 8000);
        QTRY_COMPARE(cloud.data(folderOf(source + "/older.png")), QByteArray("older"));
        QTRY_VERIFY(!upload.older(rule)["running"].toBool());
        QCOMPARE(upload.older(rule)["count"].toInt(), 0);
        QTRY_COMPARE(upload.waiting(), 0);
        QTest::qWait(1200);
        QCOMPARE(server.count("PUT"), 3); // each once
        server.goAway();
        write(source + "/later.png", "later", 0);
        write(source + "/later2.png", "later2", 0);
        QTRY_COMPARE_WITH_TIMEOUT(upload.waiting(), 2, 8000);
        upload.change(rule, "on", false);
        QCOMPARE(upload.waiting(), 0);
        QVERIFY(server.comeBack());
        upload.remove(rule);
        upload.remove("camera"); // stays
        QCOMPARE(upload.rules().size(), 1);
    }
    void olderSettingsGoOn()
    {
        const QString group = "autoupload-" + client->accountId();
        settings->store().setValue(group + "/enabled", true);
        settings->store().setValue(group + "/since", 1234567890123LL);
        AutoUpload upload(client, settings, transfers);
        const QVariantMap camera = upload.rules().first().toMap();
        QVERIFY(camera["on"].toBool());
        QCOMPARE(camera["target"].toString(), QString("/InstantUpload"));
        QCOMPARE(camera["since"].toLongLong(), 1234567890123LL);
    }

    void certificateOfTheUser()
    {
        QFile pem(QFINDTESTDATA("data/selfsigned.pem")); // made for this test, used nowhere
        QVERIFY(pem.open(QIODevice::ReadOnly));
        const QByteArray data = pem.readAll();
        const QSslCertificate own(data);
        TlsThread thread;
        thread.tls->certificate = own;
        thread.tls->key = QSslKey(data, QSsl::Rsa);
        QVERIFY(!own.isNull() && !thread.tls->key.isNull());
        thread.listen();
        QVERIFY(thread.port);
        const QString address = QStringLiteral("https://127.0.0.1:%1").arg(thread.port);
        settings->store().remove("accounts");
        Accounts accounts(client, settings);
        accounts.loginWithPassword(address, "u", "secret");
        QTRY_VERIFY(!accounts.certificate().isEmpty());
        QCOMPARE(accounts.loginState(), QString());
        QVERIFY(thread.tls->received().isEmpty()); // not a word before the user agreed
        const QVariantMap shown = accounts.certificate();
        QCOMPARE(shown["name"].toString(), QString("another.example"));
        QCOMPARE(shown["fingerprint"].toString().toLower().toLatin1(), own.digest(QCryptographicHash::Sha256).toHex());
        QVERIFY(!shown["changed"].toBool());

        accounts.trust(shown["server"].toString(), QString(64, '0')); // another one: not good enough
        accounts.loginWithPassword(address, "u", "secret");
        QTRY_VERIFY(accounts.certificate()["changed"].toBool());
        QVERIFY(thread.tls->received().isEmpty());

        accounts.trust(shown["server"].toString(), shown["fingerprint"].toString());
        accounts.loginWithPassword(address, "u", "secret");
        QTRY_VERIFY(thread.tls->received().contains("/status.php"));
        QTRY_COMPARE(accounts.loginState(), QString()); // the answer about the user makes no sense
        QVERIFY(accounts.certificate().isEmpty());

        Http::setTrusted({});
        Accounts again(client, settings); // it is remembered
        QCOMPARE(Http::trusted(shown["server"].toString()).toHex(), own.digest(QCryptographicHash::Sha256).toHex());
        // Another server with the same certificate has to be accepted for itself.
        QVERIFY(Http::trusted("127.0.0.1:1").isEmpty());
        ImageNetworkFactory factory;
        QScopedPointer<QNetworkAccessManager> images(factory.create(nullptr));
        QNetworkReply *reply = images->get(QNetworkRequest(QUrl(address + "/x")));
        QSignalSpy done(reply, &QNetworkReply::finished);
        QVERIFY(done.wait());
        QCOMPARE(reply->error(), QNetworkReply::NoError);
        Http::setTrusted({});
        settings->store().remove("accounts");
    }
};

#endif
