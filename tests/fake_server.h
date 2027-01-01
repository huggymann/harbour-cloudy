// SPDX-License-Identifier: GPL-3.0-only
// An HTTP server that answers as a test tells it to, for what a real server does only by accident:
// connections that break, revoked passwords, files that change at the wrong moment.
#ifndef CLOUDY_FAKE_SERVER_H
#define CLOUDY_FAKE_SERVER_H

#include <functional>

#include <QTcpServer>
#include <QTcpSocket>

struct FakeRequest
{
    QByteArray verb, path, head, body;
    QByteArray header(const QByteArray &name) const
    {
        for (const QByteArray &line : head.split('\n')) {
            if (line.toLower().startsWith(name.toLower() + ':'))
                return line.mid(name.size() + 1).trimmed();
        }
        return QByteArray();
    }
};

class FakeServer : public QTcpServer
{
public:
    // Gives the whole answer; the connection is closed after it.
    std::function<QByteArray(const FakeRequest &)> answer;
    QList<FakeRequest> seen;

    QString address() const { return QStringLiteral("http://127.0.0.1:%1").arg(serverPort()); }
    // Out of reach, and back again at the same address.
    void goAway()
    {
        m_port = serverPort();
        close();
        for (QTcpSocket *socket : findChildren<QTcpSocket *>())
            socket->abort();
    }
    bool comeBack() { return listen(QHostAddress::LocalHost, m_port); }
    int count(const QByteArray &verb) const
    {
        int n = 0;
        for (const FakeRequest &r : seen)
            n += r.verb == verb;
        return n;
    }
    static QByteArray reply(const QByteArray &status, const QByteArray &body = QByteArray(),
                            const QByteArray &headers = QByteArray())
    {
        return "HTTP/1.1 " + status + "\r\nConnection: close\r\nContent-Length: " + QByteArray::number(body.size())
            + "\r\n" + headers + "\r\n" + body;
    }
    static QByteArray entry(const QByteArray &path, const QByteArray &etag, int size)
    {
        return "<d:response><d:href>/remote.php/dav/files/u" + path + "</d:href><d:propstat><d:prop>"
               "<d:getlastmodified>Thu, 24 Dec 2026 10:10:00 GMT</d:getlastmodified><d:getetag>" + etag
            + "</d:getetag><d:getcontentlength>" + QByteArray::number(size) + "</d:getcontentlength><d:resourcetype/>"
              "</d:prop><d:status>HTTP/1.1 200 OK</d:status></d:propstat></d:response>";
    }
    static QByteArray listing(const QByteArray &entries)
    {
        return reply("207 Multi-Status", "<?xml version=\"1.0\"?><d:multistatus xmlns:d=\"DAV:\">" + entries
                                             + "</d:multistatus>");
    }

protected:
    void incomingConnection(qintptr handle) override
    {
        auto *socket = new QTcpSocket(this);
        socket->setSocketDescriptor(handle);
        struct State { QByteArray head, body; qint64 left = -1; bool done = false; };
        const auto state = QSharedPointer<State>::create();
        connect(socket, &QTcpSocket::readyRead, this, [this, socket, state]() {
            QByteArray data = socket->readAll();
            if (state->done)
                return;
            if (state->left < 0) {
                state->head += data;
                const int end = state->head.indexOf("\r\n\r\n");
                if (end < 0)
                    return;
                data = state->head.mid(end + 4);
                state->head.truncate(end);
                state->left = FakeRequest{{}, {}, state->head, {}}.header("Content-Length").toLongLong();
            }
            state->left -= data.size();
            state->body += data;
            if (state->left > 0)
                return;
            state->done = true;
            const QList<QByteArray> first = state->head.left(state->head.indexOf('\r')).split(' ');
            const FakeRequest request{first.value(0), first.value(1), state->head, state->body};
            seen << request;
            socket->write(answer(request));
            socket->disconnectFromHost();
        });
        connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    }

private:
    quint16 m_port = 0;
};

#endif
