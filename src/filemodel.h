// SPDX-License-Identifier: GPL-3.0-only
// One list of files: a folder, or one of the views. Shows the last known list at once (from the
// cache directory), then the server's.
#ifndef CLOUDY_FILEMODEL_H
#define CLOUDY_FILEMODEL_H

#include <QAbstractListModel>
#include <QPointer>
#include <QElapsedTimer>
#include <QSet>
#include <QTimer>
#include <QVariantList>

#include "davparser.h"

class Client;
class QNetworkReply;
class Settings;

class FileModel : public QAbstractListModel
{
    Q_OBJECT
    // "files", "favorites", "recent", "search", "trash";
    // "personal": the root without shares and team folders; "team": the team folders;
    // "media", "image", "video", "audio": below `path`; "album": the photos of the album `path`.
    Q_PROPERTY(QString view MEMBER m_view NOTIFY sourceChanged)
    Q_PROPERTY(QString path MEMBER m_path NOTIFY sourceChanged)
    Q_PROPERTY(QString query MEMBER m_query NOTIFY sourceChanged)
    // "search" in `path`, see Dav::searchBody: only this type, only of the last `days`. 0: of any age.
    Q_PROPERTY(QString type MEMBER m_type NOTIFY sourceChanged)
    Q_PROPERTY(int days MEMBER m_days NOTIFY sourceChanged)
    Q_PROPERTY(bool foldersOnly MEMBER m_foldersOnly NOTIFY sourceChanged)
    Q_PROPERTY(int limit MEMBER m_limit NOTIFY sourceChanged) // of the views that search
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(bool more READ more NOTIFY stateChanged) // the limit was reached
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool canCreate READ canCreate NOTIFY stateChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)
public:
    enum Role { EntryRole = Qt::UserRole + 1, NameRole, SelectedRole, DayRole };

    explicit FileModel(QObject *parent = nullptr);
    static void setShared(Client *client, Settings *settings);
    static void clearCache(const QString &accountId); // its lists from the cache directory

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool busy() const { return !m_reply.isNull(); }
    bool loaded() const { return m_loaded; }
    bool more() const { return m_more; }
    QString error() const { return m_error; }
    int count() const { return m_entries.size(); }
    bool canCreate() const;
    int selectedCount() const { return m_selected.size(); }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE QVariantMap get(int row) const;
    Q_INVOKABLE int rowOf(const QString &path) const; // -1: not in the list
    // The images of this list as they are now, for the viewer; it belongs to the caller (QML).
    Q_INVOKABLE QObject *images() const;
    // The same for music: the entries as they are now, in the order of this list.
    Q_INVOKABLE QVariantList tracks() const;
    Q_INVOKABLE void toggleSelected(int row);
    Q_INVOKABLE bool isSelected(int row) const;
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE QVariantList selection() const;

    // For a grid in sections: [{day, first, count}], each at most `columns` entries of one month;
    // `day` is a date in the month for its first row, otherwise null.
    Q_INVOKABLE QVariantList monthRows(int columns) const;
    static QVariantList monthRows(const QList<FileEntry> &entries, int columns);

    static void sort(QList<FileEntry> &entries, const QString &by, bool descending, bool foldersFirst,
                     bool favoritesFirst);

signals:
    void sourceChanged();
    void stateChanged();
    void countChanged();
    void selectionChanged();

private:
    void accept(const QByteArray &xml, bool fromCache);
    void refreshSoon(); // something changed on the server
    void apply(); // filter and sort m_all into m_entries
    QString cacheFile() const;
    QString root() const;
    bool isSearch() const; // asks for at most `limit` entries
    bool isFolder() const; // a folder's own list, sorted as in the settings

    QString m_view = QStringLiteral("files");
    QString m_path = QStringLiteral("/");
    QString m_query;
    QString m_type;
    int m_days = 0;
    bool m_foldersOnly = false;
    int m_limit = 100;
    QList<FileEntry> m_all;
    QList<FileEntry> m_entries;
    FileEntry m_folder; // the listed folder itself
    QSet<QString> m_selected;
    QPointer<QNetworkReply> m_reply;
    QTimer m_later;
    QElapsedTimer m_sinceRefresh;
    QByteArray m_shown; // the answer on display; an identical one changes nothing
    bool m_loaded = false;
    bool m_more = false;
    QString m_error;
};

#endif
