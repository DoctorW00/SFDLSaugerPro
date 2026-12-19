#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QFileInfo>
#include <QIcon>
#include <QNetworkProxy>
#include "headlessapp.h"
#include "mobile/AppConfigController.h"
#include "mobile/DownloadPathHelper.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setOrganizationName(QMAKE_TARGET_COMPANY);
    app.setOrganizationDomain("https://mlcboard.com");
    app.setApplicationName(APP_PRODUCT);
    app.setApplicationVersion(APP_VERSION);
    app.setWindowIcon(QIcon(":/gfx/icon.png"));

    AppConfigController settings;
    DownloadPathHelper downloadPath;

    const AppConfig &config = settings.config();

    if (!config._ftpProxyHost.isEmpty() && !config._ftpProxyPort.isEmpty()) {
        QNetworkProxy proxy(QNetworkProxy::Socks5Proxy);
        proxy.setHostName(config._ftpProxyHost);
        proxy.setPort(config._ftpProxyPort.toInt());
        if (!config._ftpProxyUser.isEmpty() && !config._ftpProxyPass.isEmpty()) {
            proxy.setUser(config._ftpProxyUser);
            proxy.setPassword(config._ftpProxyPass);
        }
        QNetworkProxy::setApplicationProxy(proxy);
    }

    HeadlessApp headless;
    headless.init(config);

    QObject::connect(&settings, &AppConfigController::configChanged, &headless, [&]() {
        headless.setConfig(settings.config());
    });

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("backend", &headless);
    engine.rootContext()->setContextProperty("settings", &settings);
    engine.rootContext()->setContextProperty("downloadPath", &downloadPath);

    const QUrl url(QStringLiteral("qrc:/main.qml"));
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreated,
                     &app, [url](QObject *obj, const QUrl &objUrl) {
                         if (!obj && url == objUrl) QCoreApplication::exit(-1);
                     }, Qt::QueuedConnection);
    engine.load(url);

    if (app.arguments().count() == 2 && QFileInfo::exists(app.arguments().at(1))) {
        headless.loadSFDL(app.arguments().at(1));
    }

    return app.exec();
}

