// SPDX-License-Identifier: GPL-3.0-only
#include <QGuiApplication>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickView>
#include <QScopedPointer>
#include <QStandardPaths>
#include <QtQml>

#include <sailfishapp.h>

#include "accounts.h"
#include "autoupload.h"
#include "client.h"
#include "errorlog.h"
#include "filemodel.h"
#include "foldersync.h"
#include "network.h"
#include "qrcode.h"
#include "settings.h"
#include "transfers.h"

namespace {
// Settings → Language: set the locale before SailfishApp loads the translations for it.
void applyLanguage()
{
    const QString lang = QSettings(Settings::filePath(), QSettings::IniFormat)
                             .value(QStringLiteral("ui/language")).toString();
    const QByteArray locale = lang == QLatin1String("de") ? "de_DE.UTF-8"
        : lang == QLatin1String("en") ? "en_GB.UTF-8" : "";
    if (!locale.isEmpty()) {
        qputenv("LANG", locale);
        qputenv("LC_ALL", locale);
    }
}
} // namespace

int main(int argc, char *argv[])
{
    applyLanguage();
    QScopedPointer<QGuiApplication> app(SailfishApp::application(argc, argv));
    // Must match the .desktop's X-Sailjail section: Sailjail only lets the app write there.
    app->setOrganizationName(QStringLiteral("org.cloudy"));
    app->setApplicationName(QStringLiteral("harbour-cloudy"));
    app->setApplicationVersion(QStringLiteral(APP_VERSION));

    ErrorLog errorLog(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/errors.log"));
    ErrorLog::watchMessages();
    Settings settings;
    Network network;
    Client client;
    Accounts accounts(&client, &settings);
    FileModel::setShared(&client, &settings);
    Transfers transfers(&client, &settings, &network);
    AutoUpload autoUpload(&client, &settings, &transfers);
    FolderSync folderSync(&client, &transfers);
    QObject::connect(&accounts, &Accounts::removed, &transfers, &Transfers::removeAccount);
    QObject::connect(&accounts, &Accounts::removed, &folderSync, &FolderSync::removeAccount);
    QObject::connect(&network, &Network::changed, &client, &Client::completeInfo);
    qmlRegisterType<FileModel>("harbour.cloudy", 1, 0, "FileModel");
    qmlRegisterType<QrCode>("harbour.cloudy", 1, 0, "QrCode");

    ImageNetworkFactory images; // outlives the view
    QScopedPointer<QQuickView> view(SailfishApp::createView());
    view->engine()->setNetworkAccessManagerFactory(&images);
    QQmlContext *ctx = view->rootContext();
    ctx->setContextProperty(QStringLiteral("settings"), &settings);
    ctx->setContextProperty(QStringLiteral("cloud"), &client);
    ctx->setContextProperty(QStringLiteral("accounts"), &accounts);
    ctx->setContextProperty(QStringLiteral("transfers"), &transfers);
    ctx->setContextProperty(QStringLiteral("autoUpload"), &autoUpload);
    ctx->setContextProperty(QStringLiteral("folderSync"), &folderSync);
    ctx->setContextProperty(QStringLiteral("errorLog"), &errorLog);
    ctx->setContextProperty(QStringLiteral("appVersion"), QStringLiteral(APP_VERSION));
    // Development aids for testing on a phone over SSH (docs/testing.md); nothing unless set.
    ctx->setContextProperty(QStringLiteral("devPage"), QString::fromUtf8(qgetenv("CLOUDY_PAGE")));
    const QStringList login = QString::fromUtf8(qgetenv("CLOUDY_LOGIN")).split(QLatin1Char(' '));
    qunsetenv("CLOUDY_LOGIN");
    view->setSource(SailfishApp::pathToMainQml());
    view->show();
    accounts.start();
    if (login.size() == 3) // server, user, app password
        accounts.loginWithPassword(login.at(0), login.at(1), login.at(2));
    return app->exec();
}
