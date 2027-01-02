// SPDX-License-Identifier: GPL-3.0-only
#include "davparser.h"

#include <QLocale>
#include <QUrl>
#include <QXmlStreamReader>

QVariantMap FileEntry::toMap() const
{
    QVariantMap m;
    m.insert(QStringLiteral("path"), path);
    m.insert(QStringLiteral("name"), name);
    m.insert(QStringLiteral("isDir"), isDir);
    m.insert(QStringLiteral("size"), size);
    m.insert(QStringLiteral("modified"), modified);
    m.insert(QStringLiteral("etag"), etag);
    m.insert(QStringLiteral("mime"), mime);
    m.insert(QStringLiteral("fileId"), fileId);
    m.insert(QStringLiteral("permissions"), permissions);
    m.insert(QStringLiteral("owner"), owner);
    m.insert(QStringLiteral("favorite"), favorite);
    m.insert(QStringLiteral("shared"), shared);
    m.insert(QStringLiteral("hasPreview"), hasPreview);
    m.insert(QStringLiteral("encrypted"), encrypted);
    m.insert(QStringLiteral("locked"), locked);
    m.insert(QStringLiteral("unreadComments"), unreadComments);
    m.insert(QStringLiteral("mount"), mount);
    m.insert(QStringLiteral("received"), received());
    m.insert(QStringLiteral("originalPath"), originalPath);
    return m;
}

namespace Dav {
namespace {

const char Props[] =
    "<d:getlastmodified/><d:getetag/><d:getcontenttype/><d:getcontentlength/><d:resourcetype/>"
    "<oc:fileid/><oc:permissions/><oc:size/><oc:favorite/><oc:share-types/>"
    "<oc:owner-display-name/><oc:comments-unread/><nc:has-preview/><nc:is-encrypted/><nc:lock/>"
    "<nc:mount-type/><nc:is-mount-root/>";
const char Namespaces[] =
    " xmlns:d=\"DAV:\" xmlns:oc=\"http://owncloud.org/ns\" xmlns:nc=\"http://nextcloud.org/ns\"";

QDateTime httpDate(const QString &text)
{
    // "Thu, 24 Dec 2026 10:10:00 GMT". By hand: QLocale takes half a second for 5000 files.
    const QString s = text.trimmed();
    static const QString months = QStringLiteral("JanFebMarAprMayJunJulAugSepOctNovDec");
    if (s.size() == 29 && s.endsWith(QLatin1String(" GMT"))) {
        const int month = months.indexOf(s.midRef(8, 3));
        const QDateTime t(QDate(s.midRef(12, 4).toInt(), month % 3 ? 0 : month / 3 + 1, s.midRef(5, 2).toInt()),
                          QTime(s.midRef(17, 2).toInt(), s.midRef(20, 2).toInt(), s.midRef(23, 2).toInt()), Qt::UTC);
        if (t.isValid())
            return t;
    }
    QDateTime t = QLocale::c().toDateTime(s, QStringLiteral("ddd, dd MMM yyyy hh:mm:ss 'GMT'"));
    t.setTimeSpec(Qt::UTC);
    return t;
}

void readProp(QXmlStreamReader &xml, FileEntry &e)
{
    const QString tag = xml.name().toString();
    if (tag == QLatin1String("resourcetype") || tag == QLatin1String("share-types")) {
        while (xml.readNextStartElement()) {
            if (tag == QLatin1String("share-types"))
                e.shared = true;
            else if (xml.name() == QLatin1String("collection"))
                e.isDir = true;
            xml.skipCurrentElement();
        }
        return;
    }
    const QString text = xml.readElementText(QXmlStreamReader::SkipChildElements);
    const bool on = text == QLatin1String("1") || text == QLatin1String("true");
    if (tag == QLatin1String("getlastmodified"))
        e.modified = httpDate(text);
    else if (tag == QLatin1String("getetag"))
        e.etag = text;
    else if (tag == QLatin1String("getcontenttype"))
        e.mime = text;
    else if (tag == QLatin1String("size") || (tag == QLatin1String("getcontentlength") && !e.size))
        e.size = text.toLongLong();
    else if (tag == QLatin1String("fileid"))
        e.fileId = text;
    else if (tag == QLatin1String("permissions"))
        e.permissions = text;
    else if (tag == QLatin1String("favorite"))
        e.favorite = on;
    else if (tag == QLatin1String("owner-display-name"))
        e.owner = text;
    else if (tag == QLatin1String("comments-unread"))
        e.unreadComments = text.toInt();
    else if (tag == QLatin1String("has-preview"))
        e.hasPreview = on;
    else if (tag == QLatin1String("is-encrypted"))
        e.encrypted = on;
    else if (tag == QLatin1String("lock"))
        e.locked = on;
    else if (tag == QLatin1String("mount-type"))
        e.mount = text;
    else if (tag == QLatin1String("is-mount-root"))
        e.mountRoot = on;
    else if (tag == QLatin1String("mount-point"))
        e.originalPath = text;
    else if (tag == QLatin1String("trashbin-filename") || tag == QLatin1String("file-name"))
        e.name = text;
    else if (tag == QLatin1String("trashbin-original-location"))
        e.originalPath = QLatin1Char('/') + text;
    else if (tag == QLatin1String("trashbin-deletion-time"))
        e.modified = QDateTime::fromMSecsSinceEpoch(text.toLongLong() * 1000, Qt::UTC);
}

} // namespace

QList<FileEntry> parse(const QByteArray &data, const QString &root, bool *ok)
{
    QList<FileEntry> entries;
    QXmlStreamReader xml(data);
    bool valid = xml.readNextStartElement() && xml.name() == QLatin1String("multistatus");
    while (valid && xml.readNextStartElement()) {
        if (xml.name() != QLatin1String("response")) {
            xml.skipCurrentElement();
            continue;
        }
        FileEntry e;
        QString href;
        while (xml.readNextStartElement()) {
            if (xml.name() == QLatin1String("href")) {
                href = QString::fromUtf8(QByteArray::fromPercentEncoding(xml.readElementText().toLatin1()));
            } else if (xml.name() == QLatin1String("propstat")) {
                // Properties the server doesn't have come empty in a 404 propstat after the 200 one.
                FileEntry candidate = e;
                bool found = false;
                while (xml.readNextStartElement()) {
                    if (xml.name() == QLatin1String("prop")) {
                        while (xml.readNextStartElement())
                            readProp(xml, candidate);
                    } else if (xml.name() == QLatin1String("status")) {
                        found = xml.readElementText().contains(QLatin1String(" 200"));
                    } else {
                        xml.skipCurrentElement();
                    }
                }
                if (found)
                    e = candidate;
            } else {
                xml.skipCurrentElement();
            }
        }
        const int at = href.indexOf(root + QLatin1Char('/'));
        if (at < 0 && !href.endsWith(root))
            continue;
        QString path = at < 0 ? QString() : href.mid(at + root.size());
        while (path.endsWith(QLatin1Char('/')))
            path.chop(1);
        e.path = path.isEmpty() ? QStringLiteral("/") : path;
        if (e.name.isEmpty())
            e.name = path.mid(path.lastIndexOf(QLatin1Char('/')) + 1);
        entries.append(e);
    }
    valid = valid && !xml.hasError();
    if (ok)
        *ok = valid;
    return valid ? entries : QList<FileEntry>();
}

QVariantList parseProps(const QByteArray &data, bool *ok)
{
    QVariantList list;
    QXmlStreamReader xml(data);
    bool valid = xml.readNextStartElement() && xml.name() == QLatin1String("multistatus");
    while (valid && xml.readNextStartElement()) {
        QVariantMap map;
        while (xml.readNextStartElement()) {
            if (xml.name() == QLatin1String("href")) {
                map.insert(QStringLiteral("href"),
                           QString::fromUtf8(QByteArray::fromPercentEncoding(xml.readElementText().toLatin1())));
            } else if (xml.name() == QLatin1String("propstat")) {
                QVariantMap props;
                bool found = false;
                while (xml.readNextStartElement()) {
                    if (xml.name() == QLatin1String("prop")) {
                        while (xml.readNextStartElement()) {
                            const QString name = xml.name().toString();
                            props.insert(name, xml.readElementText(QXmlStreamReader::SkipChildElements));
                        }
                    } else if (xml.name() == QLatin1String("status")) {
                        found = xml.readElementText().contains(QLatin1String(" 200"));
                    } else {
                        xml.skipCurrentElement();
                    }
                }
                for (auto it = props.constBegin(); found && it != props.constEnd(); ++it)
                    map.insert(it.key(), it.value());
            } else {
                xml.skipCurrentElement();
            }
        }
        list.append(map);
    }
    valid = valid && !xml.hasError();
    if (ok)
        *ok = valid;
    return valid ? list : QVariantList();
}

QByteArray encodePath(const QString &path)
{
    return QUrl::toPercentEncoding(path, "/");
}

QString parentPath(const QString &path)
{
    const int slash = path.lastIndexOf(QLatin1Char('/'));
    return slash <= 0 ? QStringLiteral("/") : path.left(slash);
}

QString joinPath(const QString &folder, const QString &name)
{
    return folder.endsWith(QLatin1Char('/')) ? folder + name : folder + QLatin1Char('/') + name;
}

QString xmlEscape(const QString &text)
{
    return text.toHtmlEscaped();
}

QString likeEscape(const QString &text)
{
    QString s = text;
    s.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
    s.replace(QLatin1Char('%'), QLatin1String("\\%"));
    s.replace(QLatin1Char('_'), QLatin1String("\\_"));
    return s;
}

QByteArray propfindBody()
{
    return QByteArray("<?xml version=\"1.0\"?><d:propfind") + Namespaces + "><d:prop>" + Props
        + "</d:prop></d:propfind>";
}

QByteArray trashBody()
{
    return QByteArray("<?xml version=\"1.0\"?><d:propfind") + Namespaces
        + "><d:prop><d:getcontenttype/><d:getcontentlength/><d:resourcetype/><oc:fileid/><oc:size/>"
          "<nc:has-preview/><nc:trashbin-filename/><nc:trashbin-original-location/>"
          "<nc:trashbin-deletion-time/></d:prop></d:propfind>";
}

QByteArray favoritesBody()
{
    return QByteArray("<?xml version=\"1.0\"?><oc:filter-files") + Namespaces + "><d:prop>" + Props
        + "</d:prop><oc:filter-rules><oc:favorite>1</oc:favorite></oc:filter-rules></oc:filter-files>";
}

QByteArray teamBody()
{
    return QByteArray("<?xml version=\"1.0\"?><d:propfind") + Namespaces + "><d:prop>" + Props
        + "<nc:mount-point/></d:prop></d:propfind>";
}

QByteArray albumsBody()
{
    return QByteArray("<?xml version=\"1.0\"?><d:propfind") + Namespaces
        + "><d:prop><nc:last-photo/><nc:nbItems/></d:prop></d:propfind>";
}

QByteArray albumBody()
{
    // file-name: the path starts with the file's id.
    return QByteArray("<?xml version=\"1.0\"?><d:propfind") + Namespaces + "><d:prop>" + Props
        + "<nc:file-name/></d:prop></d:propfind>";
}

namespace {
// What counts as a document beside text/*, without "application/".
const char *const Documents[] = {
    "pdf", "epub+zip", "rtf", "msword", "vnd.ms-excel", "vnd.ms-powerpoint",
    "vnd.openxmlformats-officedocument.wordprocessingml.document",
    "vnd.openxmlformats-officedocument.spreadsheetml.sheet",
    "vnd.openxmlformats-officedocument.presentationml.presentation",
    "vnd.oasis.opendocument.text", "vnd.oasis.opendocument.spreadsheet", "vnd.oasis.opendocument.presentation",
    "vnd.oasis.opendocument.graphics",
};
} // namespace

QByteArray searchBody(const QString &user, const QString &kind, const QString &text, int limit,
                      const QString &folder, const QString &type, const QDateTime &since)
{
    const auto like = [](const char *prop, const QString &pattern) {
        return QStringLiteral("<d:like><d:prop><d:%1/></d:prop><d:literal>%2</d:literal></d:like>")
            .arg(QLatin1String(prop), xmlEscape(pattern));
    };
    QString where;
    if (kind == QLatin1String("media")) {
        where = QStringLiteral("<d:or>") + like("getcontenttype", QStringLiteral("image/%"))
            + like("getcontenttype", QStringLiteral("video/%")) + QStringLiteral("</d:or>");
    } else if (kind == QLatin1String("image") || kind == QLatin1String("video") || kind == QLatin1String("audio")) {
        where = like("getcontenttype", kind + QStringLiteral("/%"));
    } else if (kind == QLatin1String("id")) {
        where = QStringLiteral("<d:eq><d:prop><oc:fileid/></d:prop><d:literal>%1</d:literal></d:eq>")
                    .arg(xmlEscape(text));
    } else if (kind == QLatin1String("recent")) {
        // Files only: a folder's date changes with everything inside it.
        where = QStringLiteral("<d:not><d:is-collection/></d:not>");
    } else {
        QStringList all;
        if (!text.isEmpty())
            all << like("displayname", QLatin1Char('%') + likeEscape(text) + QLatin1Char('%'));
        if (type == QLatin1String("folder")) {
            all << QStringLiteral("<d:is-collection/>");
        } else if (type == QLatin1String("document")) {
            // The server takes whole types, or everything before the "/".
            QString types = like("getcontenttype", QStringLiteral("text/%"));
            for (const char *document : Documents)
                types += like("getcontenttype", QStringLiteral("application/") + QLatin1String(document));
            all << QStringLiteral("<d:or>") + types + QStringLiteral("</d:or>");
        } else if (!type.isEmpty()) {
            all << like("getcontenttype", type + QStringLiteral("/%"));
        }
        if (since.isValid())
            all << QStringLiteral("<d:gt><d:prop><d:getlastmodified/></d:prop><d:literal>%1</d:literal></d:gt>")
                       .arg(since.toUTC().toString(Qt::ISODate));
        where = all.size() == 1 ? all.first() : QStringLiteral("<d:and>") + all.join(QString()) + QStringLiteral("</d:and>");
    }
    return QByteArray("<?xml version=\"1.0\"?><d:searchrequest") + Namespaces
        + "><d:basicsearch><d:select><d:prop>" + Props
        + "</d:prop></d:select><d:from><d:scope><d:href>/files/"
        + xmlEscape(user + (folder == QLatin1String("/") ? QString() : folder)).toUtf8() // not percent-encoded
        + "</d:href><d:depth>infinity</d:depth></d:scope></d:from><d:where>" + where.toUtf8()
        + "</d:where><d:orderby><d:order><d:prop><d:getlastmodified/></d:prop><d:descending/></d:order>"
          "</d:orderby><d:limit><d:nresults>" + QByteArray::number(limit)
        + "</d:nresults></d:limit></d:basicsearch></d:searchrequest>";
}

} // namespace Dav
