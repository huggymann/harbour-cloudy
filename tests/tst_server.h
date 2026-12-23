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
            const auto l = Dav::parse(reply->readAll(), client->filesRoot());
            if (!l.isEmpty())
                result = l.first().toMap();
            done = true;
        });
        for (int i = 0; i < 400 && !done; ++i)
            QTest::qWait(50);
        return result;
    }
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
        const QString f = make("large.bin", 35 * 1024 * 1024 + 123, 4);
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
        QVERIFY(QFile::rename(local, local + ".part"));
        transfers->download(e);
        QTRY_COMPARE_WITH_TIMEOUT(last(), QString("done"), 60000);
        QVERIFY(hash(local) != whole);
        QFile again(local);
        QVERIFY(again.open(QIODevice::ReadOnly));
        QCOMPARE(again.size(), qint64(21 * 1024 * 1024));
        QCOMPARE(again.read(4), QByteArray("KEPT"));
    }
    void cleanupTestCase()
    {
        QSignalSpy changed(client, &Client::folderChanged);
        client->remove(nullptr, folder, QJSValue());
        QVERIFY(changed.wait(30000));
    }
};

#endif
