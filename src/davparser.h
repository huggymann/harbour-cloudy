// SPDX-License-Identifier: GPL-3.0-only
// WebDAV multistatus answers → file entries, and the request bodies that ask for them. Pure
// functions, tested with answers recorded from a real server (tests/).
#ifndef CLOUDY_DAVPARSER_H
#define CLOUDY_DAVPARSER_H

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

struct FileEntry
{
    QString path;        // decoded, below the user's root: "/Photos/a.jpg"; the root is "/"
    QString name;
    bool isDir = false;
    qint64 size = 0;
    QDateTime modified;
    QString etag;
    QString mime;
    QString fileId;
    QString permissions; // "RGDNVW…": W write, D delete, N rename, V move, CK create, R share
    QString owner;
    bool favorite = false;
    bool shared = false;
    bool hasPreview = false;
    bool encrypted = false;
    bool locked = false;
    int unreadComments = 0;
    QString originalPath; // trash only: where it was

    QVariantMap toMap() const;
};

namespace Dav {

// Entries of a multistatus answer. `root` is the decoded path the entries are below, e.g.
// "/remote.php/dav/files/alice"; anything in front of it (a server in a sub-folder) is ignored.
// Entries outside of `root` are left out. ok is false when the XML is broken or cut off.
QList<FileEntry> parse(const QByteArray &xml, const QString &root, bool *ok = nullptr);

// Any multistatus: one map per response with "href" (decoded) and the text of each found property
// by its local name. For comments and versions.
QVariantList parseProps(const QByteArray &xml, bool *ok = nullptr);

QByteArray encodePath(const QString &path); // percent-encodes everything but "/"
QString parentPath(const QString &path);
QString joinPath(const QString &folder, const QString &name);
QString xmlEscape(const QString &text);
QString likeEscape(const QString &text); // for the literal of d:like

QByteArray propfindBody();
QByteArray trashBody();
QByteArray favoritesBody();
// kind: "recent", "media" or "search" (names containing `text`).
QByteArray searchBody(const QString &user, const QString &kind, const QString &text, int limit);

} // namespace Dav

#endif
