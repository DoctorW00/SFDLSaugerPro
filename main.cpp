#include "sfdlsauger.h"
#include "thememanager.h"
#include "headlessapp.h"
#include <singleapplication.h>
#include <QApplication>
#include <iostream>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

int main(int argc, char *argv[])
{
    QLoggingCategory::setFilterRules("qt.multimedia.ffmpeg.debug=false\nqt.multimedia.ffmpeg.info=false");
    QLoggingCategory::setFilterRules(
        "qt.multimedia.ffmpeg.debug=false\n"
        "qt.multimedia.ffmpeg.info=false\n"
        "qt.multimedia.playbackengine.codec=false"
        );

    // Detect -nogui mode from raw argv (QCoreApplication::arguments() is empty before app construction)
    bool noguiMode = false;
    for(int i = 1; i < argc; ++i) {
        if(qstrcmp(argv[i], "-nogui") == 0) { noguiMode = true; break; }
    }

    if(noguiMode)
    {
        // Filter -nogui out of argv before QCommandLineParser sees it
        for(int i = 0; i < argc; ++i) {
            if(qstrcmp(argv[i], "-nogui") == 0) {
                for(int j = i; j < argc - 1; ++j) argv[j] = argv[j+1];
                argc--;
                --i;
            }
        }

        try {
            QCoreApplication app(argc, argv);
            app.setOrganizationName(QMAKE_TARGET_COMPANY);
            app.setOrganizationDomain("https://mlcboard.com/");
            app.setApplicationName(APP_PRODUCT);
            app.setApplicationVersion(APP_VERSION);

            QCommandLineParser parser;
            parser.setApplicationDescription("SFDLSauger Pro - Headless/CLI mode\n\nUsage: SFDLSaugerPro -nogui [OPTIONS]");
            parser.addHelpOption();
            parser.addVersionOption();

            QCommandLineOption noguiOption("nogui", "Start without GUI (terminal mode).");
            parser.addOption(noguiOption);

            QCommandLineOption downloadPathOption(QStringList() << "o" << "download-path",
                "Override download path for this session.", "path");
            parser.addOption(downloadPathOption);

            QCommandLineOption sfdlSourcePathOption(QStringList() << "s" << "sfdl-source-path",
                "Override source path for SFDL files.", "path");
            parser.addOption(sfdlSourcePathOption);

            QCommandLineOption webserverOption("webserver", "Start the integrated webserver/WebGUI.");
            parser.addOption(webserverOption);

            QCommandLineOption ipOption("ip", "Webserver bind address.", "host");
            parser.addOption(ipOption);

            QCommandLineOption portOption("port", "Webserver port.", "port");
            parser.addOption(portOption);

            parser.setSingleDashWordOptionMode(QCommandLineParser::ParseAsLongOptions);
            parser.process(app);

            AppConfig config = AppConfig::loadFromIni();

            if(parser.isSet(downloadPathOption)) config._downloadPath = parser.value(downloadPathOption);
            if(parser.isSet(sfdlSourcePathOption)) config._sfdlSourcePath = parser.value(sfdlSourcePathOption);
            if(parser.isSet(webserverOption)) config._webserver_autostart = true;
            if(parser.isSet(ipOption)) config._webserver_host = parser.value(ipOption);
            if(parser.isSet(portOption)) config._webserver_port = parser.value(portOption);

            // Explicit webserver parameters imply the webserver should start
            if(parser.isSet(ipOption) || parser.isSet(portOption)) config._webserver_autostart = true;

            HeadlessApp headless;
            headless.init(config);
            headless.run();

            return app.exec();
        } catch(const std::exception &e) {
            std::cerr << "Error: " << e.what() << std::endl;
            return 1;
        }
    }

    // Hide console window in GUI mode
    #ifdef Q_OS_WIN
    FreeConsole();
    #endif

    // Allow secondary instances    
    SingleApplication app(argc, argv, true);

    // If this is a secondary instance
    if(app.isSecondary())
    {
        app.sendMessage(app.arguments().join('|').toUtf8());
        return 0;
    }

    app.setWindowIcon(QIcon(":/gfx/icon.png"));

    ThemeManager::instance()->init();

    SFDLSauger w;
    QObject::connect(&app, &SingleApplication::receivedMessage, &w, &SFDLSauger::loadSFDLConsol);

    QPixmap pixmap(":/gfx/icon.png");
    QSplashScreen splash(pixmap);
    splash.show();
    app.processEvents();

    #if defined(Q_OS_WIN)
    QSettings set("HKEY_CURRENT_USER\\SOFTWARE\\CLASSES", QSettings::NativeFormat);
    set.setValue(".sfdl/DefaultIcon/.",QDir::toNativeSeparators(qApp->applicationFilePath()));
    set.setValue(".sfdl/.","grafsauger.sfdlsauger.pro");
    set.setValue("grafsauger.sfdlsauger.pro/shell/open/command/.", QDir::toNativeSeparators(qApp->applicationFilePath()) + " %1");
    // set.endGroup();

    QSettings reg("HKEY_CURRENT_USER\\SOFTWARE\\Classes\\.sfdl\\DefaultIcon", QSettings::NativeFormat);
    reg.setValue("Default", QDir::toNativeSeparators(qApp->applicationFilePath() + "/") + "icon.ico");
    #endif

    app.setOrganizationName(QMAKE_TARGET_COMPANY);
    app.setOrganizationDomain("https://mlcboard.com/");
    app.setApplicationName(APP_PRODUCT);
    app.setApplicationVersion(APP_VERSION);

    QCommandLineParser parser;
    parser.setApplicationDescription("SFDLSauger Pro Console");
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption sfdlOption(QStringList() << "f" << "SFDL",
                QCoreApplication::translate("main", "Open SFDL File(s)"),
                QCoreApplication::translate("main", "SFDL File"));
    parser.addOption(sfdlOption);
    parser.setSingleDashWordOptionMode(QCommandLineParser::ParseAsLongOptions);
    parser.process(app);

    foreach(QString file, parser.values(sfdlOption))
    {
        if(!file.isEmpty())
        {
            w.loadSFDL(file);
        }
    }

    if(app.arguments().count() == 2)
    {
        w.loadSFDL(app.arguments().at(1));
    }

#if defined(Q_OS_WIN)
    // Icon comes from embedded MAINICON resource in the .rc file
#endif
    w.setWindowTitle("SFDLSauger Pro");

    splash.hide();
    w.show();

    return app.exec();
}
