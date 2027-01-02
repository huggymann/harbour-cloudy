// SPDX-License-Identifier: GPL-3.0-only
#include "errorlog.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>

namespace {

const int Keep = 200;
const int DateLength = 20; // with the space after it

QMutex mutex;
ErrorLog *instance = nullptr;
QtMessageHandler before = nullptr;

void onMessage(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    if (before)
        before(type, context, message);
    if (type == QtDebugMsg || type == QtInfoMsg)
        return;
    const QString text = ErrorLog::fromMessage(message);
    if (!text.isEmpty())
        ErrorLog::add(text);
}

// NAME="Xperia 10 III" → Xperia 10 III
QString value(const QString &file, const QByteArray &key)
{
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return QString();
    for (QByteArray line : f.read(4096).split('\n')) {
        if (line.startsWith(key + '='))
            return QString::fromUtf8(line.mid(key.size() + 1).replace('"', "")).trimmed();
    }
    return QString();
}

} // namespace

ErrorLog::ErrorLog(const QString &file, QObject *parent)
    : QObject(parent)
    , m_file(file)
{
    QFile f(m_file);
    if (f.open(QIODevice::ReadOnly))
        m_entries = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'), QString::SkipEmptyParts);
    QMutexLocker lock(&mutex);
    instance = this;
}

ErrorLog::~ErrorLog()
{
    QMutexLocker lock(&mutex);
    instance = nullptr;
}

QStringList ErrorLog::entries() const
{
    QMutexLocker lock(&mutex);
    QStringList list;
    for (const QString &entry : m_entries)
        list.prepend(entry);
    return list;
}

QString ErrorLog::phone()
{
    const QString model = value(QStringLiteral("/etc/hw-release"), "NAME");
    const QString system = value(QStringLiteral("/etc/os-release"), "VERSION_ID");
    return (model.isEmpty() ? QString() : model + QStringLiteral(", ")) + QStringLiteral("Sailfish OS ") + system;
}

void ErrorLog::clear()
{
    {
        QMutexLocker lock(&mutex);
        m_entries.clear();
        m_repeats = 1;
        QFile::remove(m_file);
    }
    emit changed();
}

void ErrorLog::add(const QString &text)
{
    QMutexLocker lock(&mutex);
    if (instance)
        instance->insert(text);
}

void ErrorLog::insert(const QString &text)
{
    const QString now = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss "));
    const QString last = m_entries.isEmpty() ? QString() : m_entries.last().mid(DateLength);
    const QString again = text + QStringLiteral(" (×%1)");
    if (last == (m_repeats > 1 ? again.arg(m_repeats) : text)) {
        m_entries.last() = now + again.arg(++m_repeats);
        if (m_repeats & (m_repeats - 1))
            return; // something that fails all the time is written at 2, 4, 8, … only
    } else {
        m_repeats = 1;
        m_entries << now + text;
        while (m_entries.size() > Keep)
            m_entries.removeFirst();
    }
    QDir().mkpath(QFileInfo(m_file).path());
    QFile f(m_file);
    if (f.open(QIODevice::WriteOnly))
        f.write(m_entries.join(QLatin1Char('\n')).toUtf8());
    QMetaObject::invokeMethod(this, "changed", Qt::QueuedConnection); // maybe from another thread
}

void ErrorLog::watchMessages()
{
    before = qInstallMessageHandler(onMessage);
}

QString ErrorLog::fromMessage(const QString &message)
{
    static const QRegularExpression page(
        QStringLiteral("/harbour-cloudy/qml/(\\S+:\\d+)\\S* (\\w*Error: .*|Unable to assign .*|Cannot .*)"));
    const QRegularExpressionMatch m = page.match(message);
    QString text = m.hasMatch() ? m.captured(1) + QLatin1Char(' ') + m.captured(2)
                 : message.startsWith(QLatin1String("cloudy: ")) ? message.mid(8) : QString();
    // Ours should have none of these; this is for what the system adds.
    text.replace(QRegularExpression(QStringLiteral("\\w+://\\S*")), QStringLiteral("<address>"));
    text.replace(QRegularExpression(QStringLiteral("/(home|run|media)/.*")), QStringLiteral("<file>"));
    text.replace(QRegularExpression(QStringLiteral("\\S+@\\S+")), QStringLiteral("<name>"));
    return text.simplified().left(300);
}

QString ErrorLog::kind(const QString &verb, const QString &path)
{
    // The part that is the same on all servers. What follows can be a name.
    static const QRegularExpression known(QStringLiteral(
        "/(?:remote\\.php/(dav(?:/(?:files|uploads|trashbin|photos|groupfolders|versions|comments|systemtags))?)"
        "|ocs/v\\d\\.php/((?:apps|core|cloud)/\\w+)|index\\.php/(login/v2(?:/poll)?))(?=/|$)"));
    const QRegularExpressionMatch m = known.match(path);
    const QString what = m.captured(1) + m.captured(2) + m.captured(3);
    return verb + QLatin1Char(' ') + (what.isEmpty() ? QStringLiteral("(other address)") : what);
}

void ErrorLog::addReply(QNetworkReply *reply)
{
    const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() == QNetworkReply::NoError && code < 400)
        return;
    const bool late = reply->property("timedOut").toBool();
    if (reply->error() == QNetworkReply::OperationCanceledError && !late)
        return; // by Cloudy, for example a list that is asked for again
    QString verb = reply->request().attribute(QNetworkRequest::CustomVerbAttribute).toString();
    if (verb.isEmpty())
        verb = reply->operation() == QNetworkAccessManager::PutOperation ? QStringLiteral("PUT")
             : reply->operation() == QNetworkAccessManager::PostOperation ? QStringLiteral("POST") : QStringLiteral("GET");
    // Asked to find out whether something is there.
    if ((verb == QLatin1String("PROPFIND") && code == 404) || (verb == QLatin1String("MKCOL") && code == 405))
        return;
    // Everything fails then: one line with the number of tries says enough.
    const QString what = code || late ? kind(verb, reply->url().path()) : QStringLiteral("server not reached");
    if (code == 404 && what.endsWith(QLatin1String("/poll"))) // not logged in yet in the browser
        return;
    QString text = what + QStringLiteral(": ");
    if (late)
        text += QStringLiteral("no answer in time");
    else if (code >= 400)
        text += QString::number(code);
    else
        text += QStringLiteral("connection error %1").arg(int(reply->error()));
    // The class of a WebDAV error: what the message says can be a file's name.
    static const QRegularExpression exception(QStringLiteral("<s:exception>([\\w\\\\]{1,100})</s:exception>"));
    const QString name = exception.match(QString::fromUtf8(reply->peek(4096))).captured(1);
    if (!name.isEmpty())
        text += QLatin1Char(' ') + name.mid(name.lastIndexOf(QLatin1Char('\\')) + 1);
    add(text);
}
