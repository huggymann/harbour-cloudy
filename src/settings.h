// SPDX-License-Identifier: GPL-3.0-only
// The user's settings and the account list (without passwords), in
// ~/.config/org.cloudy/harbour-cloudy/settings.ini, inside Sailjail's allowed config directory.
#ifndef CLOUDY_SETTINGS_H
#define CLOUDY_SETTINGS_H

#include <QObject>
#include <QSettings>

#define CLOUDY_SETTING(Type, name, setter, key, def)                                           \
public:                                                                                        \
    Type name() const { return m_settings.value(QStringLiteral(key), def).value<Type>(); }     \
    void setter(const Type &v)                                                                 \
    {                                                                                          \
        if (name() == v)                                                                       \
            return;                                                                            \
        m_settings.setValue(QStringLiteral(key), QVariant::fromValue(v));                      \
        emit name##Changed();                                                                  \
    }

class Settings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY languageChanged)
    Q_PROPERTY(bool grid READ grid WRITE setGrid NOTIFY gridChanged)
    Q_PROPERTY(QString sortBy READ sortBy WRITE setSortBy NOTIFY sortByChanged) // name, date, size
    Q_PROPERTY(bool sortDescending READ sortDescending WRITE setSortDescending NOTIFY sortDescendingChanged)
    Q_PROPERTY(bool showHidden READ showHidden WRITE setShowHidden NOTIFY showHiddenChanged)
    Q_PROPERTY(bool foldersFirst READ foldersFirst WRITE setFoldersFirst NOTIFY foldersFirstChanged)
    Q_PROPERTY(bool favoritesFirst READ favoritesFirst WRITE setFavoritesFirst NOTIFY favoritesFirstChanged)
    Q_PROPERTY(bool wifiOnly READ wifiOnly WRITE setWifiOnly NOTIFY wifiOnlyChanged) // transfers

    CLOUDY_SETTING(QString, language, setLanguage, "ui/language", QString())
    CLOUDY_SETTING(bool, grid, setGrid, "files/grid", false)
    CLOUDY_SETTING(QString, sortBy, setSortBy, "files/sortBy", QStringLiteral("name"))
    CLOUDY_SETTING(bool, sortDescending, setSortDescending, "files/sortDescending", false)
    CLOUDY_SETTING(bool, showHidden, setShowHidden, "files/showHidden", false)
    CLOUDY_SETTING(bool, foldersFirst, setFoldersFirst, "files/foldersFirst", true)
    CLOUDY_SETTING(bool, favoritesFirst, setFavoritesFirst, "files/favoritesFirst", true)
    CLOUDY_SETTING(bool, wifiOnly, setWifiOnly, "transfers/wifiOnly", false)

public:
    explicit Settings(QObject *parent = nullptr);
    // The app lock. Only a salted, slow hash of the PIN is stored; "" switches it off.
    Q_PROPERTY(bool locked READ locked NOTIFY lockedChanged)
    bool locked() const { return m_settings.contains(QStringLiteral("lock/hash")); }
    Q_INVOKABLE void setPin(const QString &pin);
    Q_INVOKABLE bool checkPin(const QString &pin) const;
    static QString filePath();
    QSettings &store() { return m_settings; }

signals:
    void lockedChanged();
    void languageChanged();
    void gridChanged();
    void sortByChanged();
    void sortDescendingChanged();
    void showHiddenChanged();
    void foldersFirstChanged();
    void favoritesFirstChanged();
    void wifiOnlyChanged();

private:
    QSettings m_settings;
};

#undef CLOUDY_SETTING

#endif
