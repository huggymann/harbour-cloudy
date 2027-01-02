// SPDX-License-Identifier: GPL-3.0-only
// What went wrong lately, for a bug report: the last entries, also of earlier starts. Nothing in it
// tells whose phone, server or files they are: requests are described by their kind, and of messages
// only those are kept that Cloudy or its pages wrote.
#ifndef CLOUDY_ERRORLOG_H
#define CLOUDY_ERRORLOG_H

#include <QObject>
#include <QStringList>

class QNetworkReply;

class ErrorLog : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QStringList entries READ entries NOTIFY changed) // newest first
    Q_PROPERTY(QString phone READ phone CONSTANT)               // model and system
public:
    explicit ErrorLog(const QString &file, QObject *parent = nullptr);
    ~ErrorLog() override;

    QStringList entries() const;
    static QString phone();
    Q_INVOKABLE void clear();

    // From any thread; nothing happens without an ErrorLog.
    static void add(const QString &text);
    static void addReply(QNetworkReply *reply); // if it failed, and not as expected
    static void watchMessages(); // qWarning() and the errors of QML

    // "" if the message is none of ours or says too much.
    static QString fromMessage(const QString &message);
    // "PROPFIND dav/files" for a request to https://cloud.example/remote.php/dav/files/anna/Letter.pdf
    static QString kind(const QString &verb, const QString &path);

signals:
    void changed();

private:
    void insert(const QString &text);

    QString m_file;
    QStringList m_entries; // oldest first: "2027-01-02 08:15:30 text"
    int m_repeats = 1;     // of the last one
};

#endif
