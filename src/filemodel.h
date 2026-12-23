// SPDX-License-Identifier: GPL-3.0-only
// One list of files: a folder, or one of the views. Shows the last known list at once (from the
// cache directory), then the server's.
#ifndef CLOUDY_FILEMODEL_H
#define CLOUDY_FILEMODEL_H

#include <QAbstractListModel>
#include <QPointer>
#include <QSet>
#include <QVariantList>

#include "davparser.h"

class Client;
class QNetworkReply;
class Settings;

class FileModel : public QAbstractListModel
{
    Q_OBJECT
    // "files", "favorites", "recent", "media", "search" or "trash".
    Q_PROPERTY(QString view MEMBER m_view NOTIFY sourceChanged)
    Q_PROPERTY(QString path MEMBER m_path NOTIFY sourceChanged)
    Q_PROPERTY(QString query MEMBER m_query NOTIFY sourceChanged)
    Q_PROPERTY(bool foldersOnly MEMBER m_foldersOnly NOTIFY sourceChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(bool loaded READ loaded NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool canCreate READ canCreate NOTIFY stateChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY selectionChanged)
public:
    enum Role { EntryRole = Qt::UserRole + 1, NameRole, SelectedRole, DayRole };

    explicit FileModel(QObject *parent = nullptr);
    static void setShared(Client *client, Settings *settings);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool busy() const { return !m_reply.isNull(); }
    bool loaded() const { return m_loaded; }
    QString error() const { return m_error; }
    int count() const { return m_entries.size(); }
    bool canCreate() const;
    int selectedCount() const { return m_selected.size(); }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE QVariantMap get(int row) const;
    Q_INVOKABLE void toggleSelected(int row);
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE QVariantList selection() const;

    static void sort(QList<FileEntry> &entries, const QString &by, bool descending, bool foldersFirst,
                     bool favoritesFirst);

signals:
    void sourceChanged();
    void stateChanged();
    void countChanged();
    void selectionChanged();

private:
    void accept(const QByteArray &xml, bool fromCache);
    void apply(); // filter and sort m_all into m_entries
    QString cacheFile() const;
    QString root() const;

    QString m_view = QStringLiteral("files");
    QString m_path = QStringLiteral("/");
    QString m_query;
    bool m_foldersOnly = false;
    QList<FileEntry> m_all;
    QList<FileEntry> m_entries;
    FileEntry m_folder; // the listed folder itself
    QSet<QString> m_selected;
    QPointer<QNetworkReply> m_reply;
    QByteArray m_shown; // the answer on display; an identical one changes nothing
    bool m_loaded = false;
    QString m_error;
};

#endif
