// SPDX-License-Identifier: GPL-3.0-only
#include <QtTest>

#include "autoupload.h"
#include "client.h"
#include "errorlog.h"
#include "davparser.h"
#include "filemodel.h"
#include "qrcode.h"
#include "settings.h"
#include "transfers.h"
#include "tst_offline.h"
#include "tst_server.h"
#include "tst_sync.h"

class TestCloudy : public QObject
{
    Q_OBJECT

    static QByteArray load(const QString &name)
    {
        QFile f(QFINDTESTDATA("data/" + name));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

private slots:
    void folderListing()
    {
        bool ok = false;
        const auto list = Dav::parse(load("folder.xml"), "/remote.php/dav/files/admin", &ok);
        QVERIFY(ok);
        QCOMPARE(list.size(), 2);
        QCOMPARE(list[0].path, QString::fromUtf8("/Tes t ü#1"));
        QVERIFY(list[0].isDir);
        QVERIFY(list[0].permissions.contains("CK"));
        const FileEntry &f = list[1];
        QCOMPARE(f.path, QString::fromUtf8("/Tes t ü#1/a%b.txt"));
        QCOMPARE(f.name, QString("a%b.txt"));
        QVERIFY(!f.isDir && f.hasPreview && !f.locked && !f.shared && !f.favorite);
        QCOMPARE(f.size, qint64(6));
        QCOMPARE(f.fileId, QString("85"));
        QCOMPARE(f.modified, QDateTime(QDate(2026, 12, 23), QTime(20, 7, 31), Qt::UTC));
    }
    // Only the shared folder itself can be left. Deleting something in it is the owner's loss.
    void receivedShare()
    {
        QByteArray xml = load("folder.xml");
        const auto received = [&xml](const QByteArray &props) {
            QByteArray changed = xml;
            changed.replace("<oc:fileid>85</oc:fileid>", "<oc:fileid>85</oc:fileid>" + props);
            return Dav::parse(changed, "/remote.php/dav/files/admin")[1].toMap()["received"].toBool();
        };
        QVERIFY(received("<nc:mount-type>shared</nc:mount-type><nc:is-mount-root>true</nc:is-mount-root>"));
        QVERIFY(!received("<nc:mount-type>shared</nc:mount-type><nc:is-mount-root>false</nc:is-mount-root>"));
        QVERIFY(!received("<nc:mount-type>shared</nc:mount-type>")); // an old server
        QVERIFY(!received("<nc:mount-type>group</nc:mount-type><nc:is-mount-root>true</nc:is-mount-root>"));
        QVERIFY(!received(""));
    }
    void logSaysNothingPrivate()
    {
        const auto kind = [](const char *path) { return ErrorLog::kind("GET", QString::fromUtf8(path)); };
        QCOMPARE(kind("/remote.php/dav/files/anna/Briefe/Kündigung.pdf"), QString("GET dav/files"));
        QCOMPARE(kind("/cloud/remote.php/dav/uploads/anna/123"), QString("GET dav/uploads"));
        QCOMPARE(kind("/remote.php/dav/"), QString("GET dav"));
        QCOMPARE(kind("/remote.php/dav/anna"), QString("GET dav"));
        QCOMPARE(kind("/ocs/v2.php/apps/files_downloadlimit/api/v1/SeCrEt/limit"), QString("GET apps/files_downloadlimit"));
        QCOMPARE(kind("/ocs/v2.php/cloud/users/anna"), QString("GET cloud/users"));
        QCOMPARE(kind("/index.php/login/v2/poll"), QString("GET login/v2/poll"));
        QCOMPARE(kind("/index.php/s/SeCrEt"), QString("GET (other address)"));

        const auto message = [](const char *text) { return ErrorLog::fromMessage(QString::fromUtf8(text)); };
        QCOMPARE(message("file:///usr/share/harbour-cloudy/qml/pages/A.qml:12:5: TypeError: Cannot read property 'x' of null"),
                 QString("pages/A.qml:12:5 TypeError: Cannot read property 'x' of null"));
        QCOMPARE(message("file:///usr/share/harbour-cloudy/qml/components/FileIcon.qml:44:5: QML Image: Error transferring "
                         "https://cloud.example/index.php/core/preview?fileId=3 - server replied: Not Found"), QString());
        QCOMPARE(message("library \"libion.so\" not found"), QString());
        QCOMPARE(message("cloudy: database: disk I/O error"), QString("database: disk I/O error"));
        QCOMPARE(message("cloudy: x https://cloud.example/s/1 anna@cloud.example"), QString("x <address> <name>"));
        QCOMPARE(message("cloudy: can't open /home/defaultuser/Documents/My letter.pdf"), QString("can't open <file>"));
    }
    void logKeepsTheLatest()
    {
        QTemporaryDir dir;
        const QString file = dir.path() + "/new/errors.log";
        const auto texts = [](const ErrorLog &log) {
            QStringList list;
            for (const QString &entry : log.entries())
                list << entry.mid(20);
            return list;
        };
        {
            ErrorLog log(file);
            QSignalSpy changed(&log, &ErrorLog::changed);
            ErrorLog::add("one");
            for (int i = 0; i < 4; ++i)
                ErrorLog::add("two");
            QTRY_VERIFY(changed.count() > 0);
            QCOMPARE(texts(log), QStringList({QString::fromUtf8("two (×4)"), "one"}));
            QVERIFY(QDateTime::fromString(log.entries().first().left(19), "yyyy-MM-dd hh:mm:ss").isValid());
        }
        ErrorLog::add("nobody listens");
        ErrorLog log(file); // the next start
        QCOMPARE(texts(log), QStringList({QString::fromUtf8("two (×4)"), "one"}));
        for (int i = 0; i < 250; ++i)
            ErrorLog::add(QString::number(i));
        QCOMPARE(log.entries().size(), 200);
        QCOMPARE(texts(log).first(), QString("249"));
        log.clear();
        QVERIFY(log.entries().isEmpty() && !QFile::exists(file));
    }
    void qrCode()
    {
        const QImage code = QrCode::draw("https://cloud.example/s/Ab3");
        QCOMPARE(code.size(), QSize(29 + 8, 29 + 8));
        QCOMPARE(code.pixel(3, 3), qRgb(255, 255, 255)); // the margin
        for (const QPoint &corner : {QPoint(4, 4), QPoint(26, 4), QPoint(4, 26)}) {
            QCOMPARE(code.pixel(corner), qRgb(0, 0, 0));
            QCOMPARE(code.pixel(corner + QPoint(1, 1)), qRgb(255, 255, 255));
            QCOMPARE(code.pixel(corner + QPoint(3, 3)), qRgb(0, 0, 0));
        }
        QVERIFY(code != QrCode::draw("https://cloud.example/s/Ab4"));
        QVERIFY(QrCode::draw(QString()).isNull());
        QVERIFY(QrCode::draw(QString(5000, 'x')).isNull()); // more than fits
    }
    void searchResult()
    {
        const auto list = Dav::parse(load("search.xml"), "/remote.php/dav/files/admin");
        QVERIFY(!list.isEmpty());
        QCOMPARE(list[0].path, QString("/Photos/Vineyard.jpg"));
        QCOMPARE(list[0].mime, QString("image/jpeg"));
    }
    void serverInSubfolder()
    {
        QByteArray xml = load("folder.xml");
        xml.replace("<d:href>/remote.php", "<d:href>/cloud/remote.php");
        QCOMPARE(Dav::parse(xml, "/remote.php/dav/files/admin")[1].name, QString("a%b.txt"));
        QVERIFY(Dav::parse(xml, "/remote.php/dav/files/someone").isEmpty());
    }
    void brokenAnswers()
    {
        bool ok = true;
        QByteArray xml = load("folder.xml");
        QVERIFY(Dav::parse(xml.left(xml.size() / 2), "/remote.php/dav/files/admin", &ok).isEmpty());
        QVERIFY(!ok);
        Dav::parse("<html>login</html>", "/x", &ok);
        QVERIFY(!ok);
    }
    void dates()
    {
        const auto read = [](const QByteArray &date) {
            QByteArray xml = "<d:multistatus xmlns:d=\"DAV:\">" + FakeServer::entry("/a", "1", 1) + "</d:multistatus>";
            xml.replace("Thu, 24 Dec 2026 10:10:00 GMT", date);
            return Dav::parse(xml, "/remote.php/dav/files/u").value(0).modified;
        };
        QCOMPARE(read("Sun, 01 Feb 2026 23:59:08 GMT"), QDateTime(QDate(2026, 2, 1), QTime(23, 59, 8), Qt::UTC));
        QCOMPARE(read("Thu, 01 Jan 1970 00:00:00 GMT"), QDateTime(QDate(1970, 1, 1), QTime(0, 0), Qt::UTC));
        QVERIFY(!read("Sun, 31 Feb 2026 23:59:08 GMT").isValid());
        QVERIFY(!read("Sun, 01 anF 2026 23:59:08 GMT").isValid());
        QVERIFY(!read("").isValid());
    }
    void paths()
    {
        QCOMPARE(Dav::encodePath(QString::fromUtf8("/ü#1/a%b?.txt")), QByteArray("/%C3%BC%231/a%25b%3F.txt"));
        QCOMPARE(Dav::parentPath("/a"), QString("/"));
        QCOMPARE(Dav::parentPath("/a/b"), QString("/a"));
        QCOMPARE(Dav::joinPath("/", "a"), QString("/a"));
        QCOMPARE(Dav::joinPath("/a", "b"), QString("/a/b"));
        QVERIFY(Dav::searchBody("me", "search", "50%<b>", 9).contains("%50\\%&lt;b&gt;%"));
    }
    void clientUrls()
    {
        Client c;
        c.setAccount("x", "https://example.org/cloud", "a b", "a b", QString());
        QCOMPARE(c.davUrl(c.filesRoot() + "/50%#.txt").toEncoded(),
                 QByteArray("https://example.org/cloud/remote.php/dav/files/a%20b/50%25%23.txt"));
    }
    void localPaths()
    {
        QCOMPARE(Transfers::localPath("/b", "/x/y z.txt"), QString("/b/x/y z.txt"));
        // A hostile server must not write outside of the folder.
        QVERIFY(Transfers::localPath("/b", "/../../.bashrc").isEmpty());
        QVERIFY(Transfers::localPath("/b", "/x/../../y").isEmpty());
        QVERIFY(Transfers::localPath("/b", "/").isEmpty());
        QCOMPARE(Transfers::numbered("/a.b/c.tar.gz", 2), QString("/a.b/c.tar (2).gz"));
        QCOMPARE(Transfers::numbered("/a.b/.hidden", 2), QString("/a.b/.hidden (2)"));
    }
    void chunks()
    {
        const qint64 mb = 1024 * 1024;
        QCOMPARE(Transfers::chunkSize(20 * mb), qint64(0));
        QCOMPARE(Transfers::chunkSize(20 * mb + 1), 10 * mb);
        const qint64 huge = 500000 * mb;
        QVERIFY(huge / Transfers::chunkSize(huge) < 10000);
    }
    void settingsStayWhereTheyWere() // or an update would lose the accounts
    {
        QCOMPARE(Settings::filePath(), QDir::homePath() + "/.config/org.cloudy/harbour-cloudy/settings.ini");
    }
    void pin()
    {
        Settings s;
        s.setPin("1234");
        QVERIFY(s.locked() && s.checkPin("1234") && !s.checkPin("12345") && !s.checkPin(""));
        s.setPin("");
        QVERIFY(!s.locked());
    }
    void newPhotos()
    {
        QTemporaryDir dir;
        for (const char *name : {"a.jpg", "b.jpg"}) {
            QFile f(dir.path() + "/" + name);
            QVERIFY(f.open(QIODevice::WriteOnly) && f.write("x") == 1);
            f.close();
            QTest::qWait(20);
        }
        const qint64 first = QFileInfo(dir.path() + "/a.jpg").lastModified().toMSecsSinceEpoch();
        const qint64 later = QDateTime::currentMSecsSinceEpoch() + 60000;
        QCOMPARE(AutoUpload::newFiles({dir.path()}, first - 1, later).size(), 2);
        QCOMPARE(AutoUpload::newFiles({dir.path()}, later, later + 1).size(), 0);
        QVERIFY(AutoUpload::newFiles({dir.path(), "/nowhere"}, first - 1, later).first().fileName() == "a.jpg");
    }
    void sorting()
    {
        const auto make = [](const char *name, bool dir, bool fav, int size) {
            FileEntry e;
            e.name = QString::fromLatin1(name);
            e.isDir = dir;
            e.favorite = fav;
            e.size = size;
            return e;
        };
        QList<FileEntry> l{make("b10", false, false, 1), make("B2", false, false, 5), make("z", true, false, 0),
                           make("y", false, true, 3)};
        const auto names = [&l]() {
            QStringList n;
            for (const FileEntry &e : l)
                n << e.name;
            return n.join(' ');
        };
        FileModel::sort(l, "name", false, true, true);
        QCOMPARE(names(), QString("y z B2 b10"));
        FileModel::sort(l, "size", true, true, false);
        QCOMPARE(names(), QString("z B2 y b10"));
    }
    void monthRows()
    {
        QList<FileEntry> l;
        const auto add = [&l](int month, int n) {
            for (int i = 0; i < n; ++i) {
                FileEntry e;
                e.modified = QDateTime(QDate(2026, month, 15), QTime(12, 0), Qt::UTC);
                l.append(e);
            }
        };
        QVERIFY(FileModel::monthRows(l, 3).isEmpty());
        add(5, 4);
        add(3, 3);
        add(2, 1);
        QStringList rows;
        for (const QVariant &v : FileModel::monthRows(l, 3)) {
            const QVariantMap m = v.toMap();
            rows << QString("%1:%2+%3").arg(m["day"].toDate().month()).arg(m["first"].toInt()).arg(m["count"].toInt());
        }
        QCOMPARE(rows.join(' '), QString("5:0+3 0:3+1 3:4+3 2:7+1"));
    }
    void searchBodies()
    {
        const QByteArray folder = Dav::searchBody("me", "image", "", 9, QString::fromUtf8("/Fötos <1>"));
        QVERIFY(folder.contains("<d:href>/files/me/F\xc3\xb6tos &lt;1&gt;</d:href>"));
        QVERIFY(folder.contains("image/%") && !folder.contains("video/%"));
        const QByteArray plain = Dav::searchBody("me", "search", "50%", 9);
        QVERIFY(plain.contains("<d:where><d:like>") && plain.contains("%50\\%%"));
        const QByteArray filtered = Dav::searchBody("me", "search", "a", 9, "/", "document",
                                                    QDateTime(QDate(2026, 12, 24), QTime(12, 0), Qt::UTC));
        QVERIFY(filtered.contains("<d:where><d:and><d:like>") && filtered.contains(">application/pdf<"));
        QVERIFY(filtered.contains("<d:literal>2026-12-24T12:00:00Z</d:literal></d:gt></d:and></d:where>"));
        QVERIFY(Dav::searchBody("me", "search", "", 9, "/", "folder").contains("<d:where><d:is-collection/></d:where>"));
        const QByteArray id = Dav::searchBody("me", "id", "12", 1);
        QVERIFY(id.contains("<oc:fileid/></d:prop><d:literal>12<") && id.contains("<d:href>/files/me</d:href>"));
    }
};

// With "server" as the first argument: against a real server (docs/testing.md); with "sync":
// tst_sync.h. Each is a process with a home of its own, so that they can run at the same time.
// What follows goes to QtTest, as the name of a single test.
int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName("org.cloudy");
    QCoreApplication::setApplicationName("tst_cloudy");
    if (argc > 1 && !qstrcmp(argv[1], "server")) {
        TestServer server;
        return QTest::qExec(&server, argc - 1, argv + 1);
    }
    if (argc > 1 && !qstrcmp(argv[1], "sync")) {
        TestSync sync;
        return QTest::qExec(&sync, argc - 1, argv + 1);
    }
    TestCloudy unit;
    const int failed = QTest::qExec(&unit, argc, argv);
    TestOffline offline;
    return failed + QTest::qExec(&offline, argc, argv);
}
#include "tst_cloudy.moc"
