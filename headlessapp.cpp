#include "headlessapp.h"
#include "utils.h"
#include "sfdl.h"
#include "ftplistfiles.h"
#include "ftpdownload.h"
#include "api.h"
#include <QCoreApplication>
#include <QFile>
#include <QDir>
#include <QSettings>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QRegularExpression>
#include <QTimer>
#ifndef Q_OS_IOS
#include <QProcess>
#endif
#include <QMap>
#include <QMutex>
#include <QMutexLocker>
#include <QDateTime>
#include <QTextStream>
#include <QThread>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

// ANSI color codes for terminal output
static const char *ANSI_RESET = "\033[0m";
static const char *ANSI_RED = "\033[31m";
static const char *ANSI_GREEN = "\033[32m";
static const char *ANSI_YELLOW = "\033[33m";
static const char *ANSI_BLUE = "\033[34m";
static const char *ANSI_CYAN = "\033[36m";
static const char *ANSI_BOLD = "\033[1m";

// Local copy of SFDLSauger::removeDuplicateSlashes (sfdlsauger.cpp:1242) — not a member here
static QString removeDuplicateSlashes(QString path)
{
    return path.split('/', Qt::SkipEmptyParts).join('/');
}

// Local copy of SFDLSauger::dirFromFilePath (sfdlsauger.cpp:1193) — not a member here
static QStringList dirFromFilePath(QString filePath)
{
    QRegularExpression regex("[/\\\\]");
    QStringList pathParts = filePath.split(regex);
    QString fileName = pathParts.last();
    QString cleanPath = filePath.left(filePath.length() - fileName.length());
    return QStringList() << cleanPath << fileName;
}

HeadlessApp::HeadlessApp(QObject *parent) : QObject(parent)
{
    m_downloadManager = new DownloadManager(this);
    connect(m_downloadManager, &DownloadManager::slotReleased, this, &HeadlessApp::onSlotReleased);
    connect(m_downloadManager, &DownloadManager::downloadProgress, this, &HeadlessApp::updateDownloadProgress);
    connect(m_downloadManager, &DownloadManager::chunkedDownloadProgress, this, &HeadlessApp::updateChunkedDownloadProgress);
    connect(m_downloadManager, &DownloadManager::chunkFinished, this, &HeadlessApp::onChunkFinished);
    connect(m_downloadManager, &DownloadManager::downloadErrorOccurred, this, &HeadlessApp::downloadError);
    connect(m_downloadManager, &DownloadManager::logText, this, [this](const QString &text) { log(text); });
    connect(m_downloadManager, &DownloadManager::fileStatusChanged, this,
            [this](const QString &tabID, int row, const QString &statusMsg, int status) {
        applyFileStatus(tabID, row, status, statusMsg);
    });
    m_processStepManager = new ProcessStepManager(this);
    m_webServerManager = new WebServerManager(&m_config, this);
    m_speedReportGenerator = new SpeedReportGenerator(this);
    m_unrarManager = new UnrarManager(this);
    m_fileCleanupManager = new FileCleanupManager(this);
    m_crcSfvManager = new CrcSfvManager(4, this);
    connect(m_crcSfvManager, &CrcSfvManager::crcCalculated, this, &HeadlessApp::updateCRC32);
    m_fileWatcherManager = new FileWatcherManager(&m_config, this);
    m_systemCommandManager = new SystemCommandManager(this);
    m_notificationClient = new NotificationClient(&m_config, this);
}

HeadlessApp::~HeadlessApp() {}

#ifdef Q_OS_WIN
static void enableAnsiColors()
{
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if(hOut == INVALID_HANDLE_VALUE || hOut == NULL) return;

    DWORD mode = 0;
    if(!GetConsoleMode(hOut, &mode)) return;

    // Windows Terminal / modern consoles already support this, but enable it explicitly
    if(!SetConsoleMode(hOut, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) return;
}
#endif

void HeadlessApp::init(const AppConfig &config)
{
    m_config = config;
    m_webServerManager = new WebServerManager(&m_config, this);

#ifdef Q_OS_WIN
    enableAnsiColors();
#endif
}

void HeadlessApp::log(const QString &msg, const QString &color)
{
    const QString dateNtime = QDateTime::currentDateTime().toString("dd-MM-yyyy hh:mm:ss");
    const QString stampedMsg = QStringLiteral("[%1] %2").arg(dateNtime, msg);

    if(color.isEmpty()) {
        QTextStream out(stdout);
        out << stampedMsg << "\n";
        out.flush();
    } else {
        QTextStream out(stdout);
        out << color << stampedMsg << ANSI_RESET << "\n";
        out.flush();
    }

    if(m_webServerManager && m_webServerManager->isRunning()) {
        const QString htmlLine = QStringLiteral("<font color=\"grey\">[%1]</font> %2").arg(dateNtime, msg);
        m_webServerManager->forwardAppLog(htmlLine);
    }

    QString plain = stampedMsg;
    plain.remove(QRegularExpression("\x1b\\[[0-9;]*m"));
    plain.remove(QRegularExpression("<[^>]*>"));
    plain = plain.trimmed();
    if(!plain.isEmpty()) emit logText(plain);
}

void HeadlessApp::logOk(const QString &msg) { log(msg, ANSI_GREEN); }
void HeadlessApp::logWarn(const QString &msg) { log(msg, ANSI_YELLOW); }
void HeadlessApp::logErr(const QString &msg) { log(msg, ANSI_RED); }

void HeadlessApp::bytes2Human(qint64 bytes)
{
    // Simple human-readable byte formatter
    static const char *units[] = {"B", "KB", "MB", "GB", "TB"};
    int idx = 0;
    double val = static_cast<double>(bytes);
    while(val >= 1024.0 && idx < 4) { val /= 1024.0; ++idx; }
    log(QString("%1 %2").arg(val, 0, 'f', 2).arg(units[idx]));
}

QString HeadlessApp::checkSameDownloads(const QString &name)
{
    // Check if a tab with this name already exists; if so, append a counter
    if(m_tabInfos.contains(name)) {
        int counter = 1;
        while(m_tabInfos.contains(name + QString("_%1").arg(counter))) ++counter;
        return name + QString("_%1").arg(counter);
    }
    return name;
}

void HeadlessApp::run()
{
    m_running = true;
    log(QString("Willkommen bei %1 v%2 (Headless/Webserver-Modus)!").arg(APP_PRODUCT, APP_VERSION), QString(ANSI_CYAN) + ANSI_BOLD);
    log("SFDLSauger Pro - Headless Mode", ANSI_CYAN);
    log(QString("Download-Pfad: %1").arg(m_config._downloadPath));
    log(QString("SFDL-Quellpfad: %1").arg(m_config._sfdlSourcePath));

    // Auto-start webserver if configured
    if(m_config._webserver_autostart) {
        startWebServer();
    }

    // Auto-start file watcher if configured
    if(m_config._filewatcher && !m_config._filewatcher_path.isEmpty()) {
        startFileWatching();
    }

    // Restore previously completed sessions so they appear in the webgui listing
    loadPersistedSessions();

    log("Bereit. Warte auf SFDL-Dateien...", ANSI_BLUE);
}

void HeadlessApp::loadSFDL(const QString &file)
{
    log(QString("%1 wird verarbeitet!").arg(file), ANSI_CYAN);

    auto sfdlFile = new sfdl();
    auto thread = new QThread;

    sfdlFile->setSFDL(file, m_config._sfdlPasswords);
    sfdlFile->moveToThread(thread);

    connect(sfdlFile, &sfdl::sendSFDLData, this, &HeadlessApp::chkSFDLData);
    connect(sfdlFile, &sfdl::sendWarning, this, [this](const QString &label, const QString &text) {
        logWarn(QString("[%1] %2").arg(label, text));
    });
    connect(sfdlFile, &sfdl::sendLogText, this, [this](const QString &text) { log(text, ANSI_BLUE); });
    connect(thread, &QThread::started, sfdlFile, &sfdl::readSFDL);
    connect(sfdlFile, &sfdl::finished, sfdlFile, &QObject::deleteLater);
    connect(sfdlFile, &QObject::destroyed, thread, &QThread::quit);
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);

    thread->start();
}

void HeadlessApp::chkSFDLData(const QStringList &data, const QStringList &files)
{
    if(!files.count())
    {
        log(data.at(1).split("|").at(1) + ": Lade FTP-Inhaltsverzeichnis ...", ANSI_BLUE);

        auto listFTP = new FTPListFiles;
        auto thread = new QThread;

        connect(listFTP, &FTPListFiles::sendWarning, this, [this](const QString &label, const QString &text) {
            logWarn(QString("[%1] %2").arg(label, text));
        });
        connect(listFTP, &FTPListFiles::sendLogText, this, [this](const QString &text) { log(text, ANSI_BLUE); });
        connect(listFTP, &FTPListFiles::sendFTPData, this, &HeadlessApp::getSFDLData);

        const QString ftpHost  = data.at(7).split("|").at(1);
        const int     ftpPort  = data.at(8).split("|").at(1).toInt();
        const QString ftpUser  = data.at(9).split("|").at(1);
        const QString ftpPass  = data.at(10).split("|").at(1);
        const QString ftpPath  = data.at(21).split("|").at(1);
        const QString pHost    = m_config._ftpProxyHost;
        const QString pPort    = m_config._ftpProxyPort;
        const QString pUser    = m_config._ftpProxyUser;
        const QString pPass    = m_config._ftpProxyPass;
        const int     ftpTo    = m_config._ftpTimeout;
        const bool    ftpDebug = m_config._ftpDebug;
        const int     ftpToTra = m_config._ftpTimeoutTransfer;

        listFTP->moveToThread(thread);

        connect(thread, &QThread::started, listFTP, [=]() {
            listFTP->ftpList(ftpHost, ftpPort, ftpUser, ftpPass, ftpPath,
                             pHost, pPort, pUser, pPass, data, ftpTo, ftpDebug, ftpToTra);
            listFTP->deleteLater();
        });

        connect(listFTP, &QObject::destroyed, thread, &QThread::quit);
        connect(thread, &QThread::finished, thread, &QObject::deleteLater);


        thread->start();
    }
    else
    {
        getSFDLData(data, files);
    }
}

void HeadlessApp::getSFDLData(const QStringList &data, const QStringList &files)
{
    if(data.count() == 0) return;

    QString tabName = data.at(1).split("|").at(1);
    tabName = checkSameDownloads(tabName);

    int dataid = g_sessionID++;

    // Create download session model
    DownloadSessionModel *model = new DownloadSessionModel(this);
    m_tabModels.insert(tabName, model);
    emit tabChanged();

    DownloadSessionInfo sessionInfo;
    sessionInfo.sessionId = dataid;
    sessionInfo.downloadName = tabName;
    sessionInfo.host = data.at(7).split("|").at(1);
    sessionInfo.port = data.at(8).split("|").at(1);
    sessionInfo.user = data.at(9).split("|").at(1);
    sessionInfo.pass = data.at(10).split("|").at(1);
    sessionInfo.sfdlFullPath = data.at(0).split("|").at(1);
    model->setSessionInfo(sessionInfo);

    // Status model
    SessionStatusModel *statusModel = new SessionStatusModel(this);
    m_statusModels.insert(tabName, statusModel);
    SessionDataModel *dataModel = new SessionDataModel(this);
    m_dataModels.insert(tabName, dataModel);

    DownloadSessionInfo info = model->sessionInfo();
    statusModel->setTotalSizeFields(QString::number(info.totalSizeBytes), QString());
    statusModel->setStatus(info.statusMsg, QString::number(info.statusId));
    statusModel->setTotalSizeRaw(QString::number(info.totalSizeBytes));
    statusModel->setTotalSizeHuman(QString());
    statusModel->setSfdlFullPath(info.sfdlFullPath);
    statusModel->setDownloadName(info.downloadName);
    statusModel->setHost(info.host);
    statusModel->setPort(info.port);
    statusModel->setUser(info.user);
    statusModel->setPass(info.pass);

    // Data model
    QList<QPair<QString, QString>> dataPairs;
    for(const QString &entry : data) {
        QStringList parts = entry.split("|");
        if(parts.size() >= 2) dataPairs.append(qMakePair(parts.at(0), parts.at(1)));
    }
    dataModel->setDataList(dataPairs);
    dataModel->setTotalDownloadSize(QString::number(info.totalSizeBytes), QString());

    // File rows — mirror GUI getSFDLData exactly (sfdlsauger.cpp:754-790):
    // raw FTP path in column 0, relative download subpath in column 1, size after "|"
    qint64 totalSize = 0;
    for(int i = 0; i < files.size(); ++i) {
        QString filePathSplit = files.at(i).split("|").at(0);
        qint16 pos = filePathSplit.lastIndexOf(QChar('/'));
        QString baseName = filePathSplit.mid(pos);
        if(baseName.startsWith("/")) baseName.remove(0, 1);
        bool excluded = false;
        const QStringList excludeList = m_config._excludeFilesFromDownload;
        for(const QString &ex : excludeList) {
            QRegularExpression regex(QRegularExpression::escape(ex), QRegularExpression::CaseInsensitiveOption);
            if(regex.match(baseName).hasMatch()) { excluded = true; break; }
        }
        QString dlFileName = removeDuplicateSlashes(returnSubPath(filePathSplit, tabName));
        if(dlFileName.isEmpty()) dlFileName = baseName;
        qint64 size = files.at(i).split("|").at(1).toLongLong();
        model->addFileRow(filePathSplit, dlFileName, size, !excluded);
        if(!excluded) totalSize += size;
    }

    info.totalSizeBytes = totalSize;
    model->setSessionInfo(info);
    statusModel->setTotalSizeFields(QString::number(totalSize), QString());
    dataModel->setTotalDownloadSize(QString::number(totalSize), QString());

    TabInfo ti;
    ti.name = tabName;
    ti.sessionId = dataid;
    m_tabInfos.insert(tabName, ti);

    // CLI mode: check for existing files to support resume
    chkForExisitingFiles(tabName);

    // Auto-start only when the "auto downloads" setting is enabled
    if(m_config._auto_downloads) {
        startDownload(tabName);
        emit tabChanged();
    }
}

void HeadlessApp::startDownload(const QString &tabID, bool userInitiated)
{
    Q_UNUSED(userInitiated);

    if(m_downloadManager->isTabStopped(tabID)) {
        return;
    }

    int maxDownloads = m_config._max_downloads;
    if(m_downloadManager->getRunningDownloads() >= maxDownloads) {
        return;
    }

    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model) { log("startDownload: no model for tab"); return; }

    int rowCount = model->getRowCount();
    QList<DownloadTask> downloadList;

    const DownloadSessionInfo &info = model->sessionInfo();

    int slotsAvailable = maxDownloads - m_downloadManager->getRunningDownloads();
    if (slotsAvailable <= 0) return;

    for(int row = 0; row < rowCount; ++row) {
        if (downloadList.size() >= slotsAvailable) break;
        if (m_downloadManager->rowHasActiveWorker(tabID, row)) continue;

        int statusId = model->getFileStatusId(row);
        bool checked = model->isFileChecked(row);

        if((statusId == 0 || statusId == 9) && checked) {
            QString rawFullFtpPath = model->getFileFtpPath(row).normalized(QString::NormalizationForm_C);
            QStringList ftpParts = dirFromFilePath(rawFullFtpPath);
            QString ftpDir = ftpParts.at(0);
            ftpDir.replace('\\', '/');
            QString pureFtpFileName = ftpParts.at(1);

            QString relSubFile = model->getFileDisplayName(row);
            if (m_config._flatDownloads) {
                relSubFile = QFileInfo(relSubFile).fileName();
            }

            QString targetFile = QDir::cleanPath(m_config._downloadPath + "/" + tabID + "/" + relSubFile);
            QString localSaveDir = QDir::toNativeSeparators(QFileInfo(targetFile).absolutePath());
            QDir().mkpath(localSaveDir);

            QStringList params;
            params << tabID << info.host << info.port << info.user << info.pass << ftpDir
                   << localSaveDir << pureFtpFileName << QString::number(row)
                   << m_config._ftpProxyHost << m_config._ftpProxyPort
                   << m_config._ftpProxyUser << m_config._ftpProxyPass
                   << QString::number(m_config._ftpTimeout)
                   << (m_config._ftpDebug ? QStringLiteral("1") : QStringLiteral("0"))
                   << QString::number(m_config._ftpTimeoutTransfer);

            DownloadTask task;
            task.tabID = tabID;
            task.row = row;
            task.params = params;
            downloadList.append(task);
        }
    }

    if(downloadList.isEmpty()) return;

    m_downloadManager->startDownloads(downloadList, maxDownloads);
}

void HeadlessApp::applyFileStatus(const QString &tabID, int row, int status, const QString &msg)
{
    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model) return;

    model->setRowStatus(row, msg, status);

    if(status == 9) {
        model->setRowStatus(row, msg, status);
        return;
    }

    if(status == 10) {
        qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (model->data(model->index(row, DownloadColumn::Col_TimeStart)).toLongLong() == 0) {
            model->setRowTimeStart(row, now);
        }
        model->setRowTimeLast(row, now);

        qint64 fileSize = model->getFileBytesRead(row);
        if (fileSize <= 0) fileSize = model->getFileSize(row);
        model->setRowProgress(row, fileSize, fileSize, 100);
        log(model->getFileDisplayName(row) + ": Fertig!", ANSI_GREEN);

        bool allComplete = true;
        int rowCount = model->getRowCount();
        for(int r = 0; r < rowCount; ++r) {
            if(!model->isFileChecked(r)) continue;
            int st = model->getFileStatusId(r);
            if(st != 10 && st != 9) { allComplete = false; break; }
        }

        if(allComplete) {
            for(int r = 0; r < model->getRowCount(); ++r) {
                qint64 sz = model->getFileSize(r);
                model->setRowProgress(r, sz, sz, 100);
            }
            TabInfo ti = m_tabInfos.value(tabID);
            QString sfdlPath = ti.name;
            QString downloadPath = m_config._downloadPath + "/" + tabID + "/";
            QDir().mkpath(downloadPath);
            QString target = downloadPath + QFileInfo(sfdlPath).fileName();
            QFile::rename(sfdlPath, target);
            emit tabChanged();
            runNextStep();
        } else {
            startDownload(tabID);
        }
        return;
    }

    if(status == 2 || status == 3) {
        QTimer::singleShot(3000, this, [this, tabID, row, model]() {
            if(!m_downloadManager->isTabStopped(tabID) && model) {
                model->setRowStatus(row, "Wiederhole ...", 0);
                startDownload(tabID);
            }
        });
    }
}

bool HeadlessApp::allDownloadsDone(const QString &tabID)
{
    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model) return false;
    return model->allFilesComplete();
}

void HeadlessApp::sendNotifications(const QString &tabID)
{
    if(!m_config._send_notifications) {
        runNextStep();
        return;
    }

    QString title = "SFDLSauger Pro";
    QString message = "Download abgeschlossen: " + tabID;

    if(m_config._pushover_token.isEmpty() && m_config._pushsafer_token.isEmpty() && m_config._email_host.isEmpty()) {
        runNextStep();
        return;
    }

    if(!m_config._pushover_token.isEmpty()) {
        m_notificationClient->sendMessage(NotificationClient::Pushover, title, message);
    }
    if(!m_config._pushsafer_token.isEmpty()) {
        m_notificationClient->sendMessage(NotificationClient::Pushsafer, title, message);
    }
    if(!m_config._email_host.isEmpty()) {
        m_notificationClient->sendMessage(NotificationClient::Email, title, message);
    }

    runNextStep();
}

void HeadlessApp::startSystemCommands(const QString &tabID)
{
    QString downloadPath = m_config._downloadPath + "/" + tabID + "/";
    QVector<CustomCommand> commands = m_config.customCommands;
    m_systemCommandManager->startCommands(tabID, downloadPath, commands);
    runNextStep();
}

void HeadlessApp::chkAllTabDownloadsAreDone(const QString &tabID)
{
    // Check all tabs done
    bool allDone = true;
    for(auto it = m_tabInfos.constBegin(); it != m_tabInfos.constEnd(); ++it) {
        if(!allDownloadsDone(it.key())) {
            allDone = false;
            break;
        }
    }

    if(allDone) {
        shutdownPC();
    }
}

void HeadlessApp::shutdownPC()
{
    if(!m_config._shutdown_pc) return;

#if defined(Q_OS_WIN)
    QProcess::startDetached("shutdown", QStringList() << "/s" << "/t" << "0");
#elif defined(Q_OS_MACOS)
    QProcess::startDetached("osascript", QStringList()
        << "-e" << "tell application \"System Events\" to shut down");
#elif defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
    QProcess::startDetached("systemctl", QStringList() << "poweroff");
#endif
}

void HeadlessApp::createSpeedreport(const QString &tabID)
{
    if(!m_config._speedreport_create) {
        runNextStep();
        return;
    }

    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model) { runNextStep(); return; }

    SessionDataModel *dataModel = m_dataModels.value(tabID);

    SpeedReportData data;
    data.tabId = tabID;
    data.uploader = dataModel ? dataModel->getValue("uploader") : QString();
    data.totalFileCount = model->getRowCount();
    data.sizeLoaded = AppConfig::formatBytes(static_cast<double>(model->getTotalDownloadedBytes()));
    data.mbSec = 0;
    data.zeit = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss");
    data.fileList = QStringList();

    QString downloadPath = m_config._downloadPath + "/" + tabID + "/";
    m_speedReportGenerator->generate(data, downloadPath, m_config._speedreport_create,
                                     m_config._speedreport_list_files, m_config._speedreport_auto_open);
    runNextStep();
}

void HeadlessApp::crc32Check(const QString &tabID)
{
    if(!m_config._crc32Check) {
        runNextStep();
        return;
    }

    QString downloadPath = m_config._downloadPath + "/" + tabID + "/";
    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model) { runNextStep(); return; }

    QList<CrcTask> tasks;
    int rowCount = model->getRowCount();
    for(int row = 0; row < rowCount; ++row) {
        if(model->isFileChecked(row) && model->getFileStatusId(row) == 10 && model->getFileCrc32(row).isEmpty()) {
            CrcTask task;
            task.id = tabID;
            task.row = row;
            task.filePath = downloadPath + model->getFileDisplayName(row);
            tasks.append(task);
        }
    }

    if(tasks.isEmpty()) { runNextStep(); return; }

    connect(m_crcSfvManager, &CrcSfvManager::allTasksDone, this, &HeadlessApp::onCrcAllTasksDone);
    m_crcSfvManager->startCrcCheck(tasks);
}

void HeadlessApp::onCrcAllTasksDone(const QString &tabID)
{
    if(m_config._sfvCheck) {
        sfvCheck(tabID);
    } else {
        runNextStep();
    }
}

void HeadlessApp::updateCRC32(const QString &tabID, int row, const QString &crc)
{
    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(model) model->setRowCrc32(row, crc);
}

void HeadlessApp::sfvCheck(const QString &tabID)
{
    if(!m_config._sfvCheck) {
        runNextStep();
        return;
    }

    // Wait until all rows have CRC32
    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model) { runNextStep(); return; }

    int rowCount = model->getRowCount();
    bool allHaveCrc = true;
    for(int row = 0; row < rowCount; ++row) {
        if(model->isFileChecked(row) && model->getFileCrc32(row).isEmpty()) {
            allHaveCrc = false;
            break;
        }
    }

    if(!allHaveCrc) {
        QTimer::singleShot(1000, this, [this, tabID]() { sfvCheck(tabID); });
        return;
    }

    // Parse .sfv files per directory
    QString downloadPath = m_config._downloadPath + "/" + tabID + "/";
    QDir dir(downloadPath);
    QStringList sfvFiles = dir.entryList(QStringList() << "*.sfv", QDir::Files);

    for(const QString &sfvFile : sfvFiles) {
        QFile f(downloadPath + sfvFile);
        if(!f.open(QIODevice::ReadOnly | QIODevice::Text)) continue;

        QTextStream in(&f);
        QRegularExpression re("^([^;].+) ([0-9a-zA-Z]{8})$");

        while(!in.atEnd()) {
            QString line = in.readLine();
            QRegularExpressionMatch m = re.match(line);
            if(m.hasMatch()) {
                QString fileName = m.captured(1);
                QString expectedCrc = m.captured(2);
                int row = -1;
                for(int r = 0; r < rowCount; ++r) {
                    if(model->getFileDisplayName(r) == fileName) { row = r; break; }
                }
                if(row >= 0) {
                    QString actualCrc = model->getFileCrc32(row);
                    model->setRowSfv(row, actualCrc.toLower() == expectedCrc.toLower() ? "OK" : "FAIL");
                }
            }
        }
    }

    runNextStep();
}

void HeadlessApp::chkForExisitingFiles(const QString &tabID)
{
    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model) return;

    QString downloadPath = m_config._downloadPath + "/" + tabID + "/";
    qint64 totalResume = 0;

    int rowCount = model->getRowCount();
    for(int row = 0; row < rowCount; ++row) {
        QString fileName = model->getFileDisplayName(row);
        if (m_config._flatDownloads) {
            fileName = QFileInfo(fileName).fileName();
        }
        QString filePath = downloadPath + fileName;
        QFileInfo fi(filePath);
        if(fi.exists() && fi.size() > 0) {
            qint64 existingSize = fi.size();
            qint64 expectedSize = model->getFileSize(row);
            model->setRowResume(row, existingSize);
            if (expectedSize > 0 && existingSize >= expectedSize) {
                model->setRowProgress(row, existingSize, expectedSize, 100);
                model->setRowStatus(row, "Fertig!", 10);
            } else {
                int pct = expectedSize > 0 ? static_cast<int>(existingSize * 100 / expectedSize) : 0;
                model->setRowProgress(row, existingSize, expectedSize, pct);
            }
            totalResume += existingSize;
        }
    }

    SessionStatusModel *statusModel = m_statusModels.value(tabID);
    if(statusModel) statusModel->setResume(QString::number(totalResume));
}

void HeadlessApp::unrarDeleteFiles(const QString &tabID)
{
    if(!m_config._unrarAutoDelete) {
        runNextStep();
        return;
    }

    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model) { runNextStep(); return; }

    QString downloadPath = m_config._downloadPath;
    QStringList filePaths;
    int rowCount = model->getRowCount();
    for(int row = 0; row < rowCount; ++row) {
        if(model->isFileChecked(row)) {
            filePaths.append(model->getFileDisplayName(row));
        }
    }

    connect(m_fileCleanupManager, &FileCleanupManager::cleanupFinished, this, [this](int, QStringList) {
        runNextStep();
    });
    if(!m_fileCleanupManager->deleteRarFiles(tabID, filePaths, downloadPath, m_config._unrarAutoDelete)) {
        runNextStep();
    }
}

void HeadlessApp::unrarFiles(const QString &tabID)
{
    if(!m_config._unrarAutoEtract) {
        runNextStep();
        return;
    }

    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model) { runNextStep(); return; }

    QString downloadPath = m_config._downloadPath + "/" + tabID + "/";
    QRegularExpression rarRe("(part[1].rar|[^part2-99999].rar|.+.rar)$", QRegularExpression::CaseInsensitiveOption);

    QList<UnrarJob> jobs;
    int rowCount = model->getRowCount();
    for(int row = 0; row < rowCount; ++row) {
        QString fileName = model->getFileDisplayName(row);
        QString filePath = downloadPath + fileName;
        if(QFile::exists(filePath) && rarRe.match(fileName).hasMatch()) {
            UnrarJob job;
            job.id = tabID;
            job.filePath = filePath;
            job.extractPath = downloadPath;
            jobs.append(job);
        }
    }

    if(jobs.isEmpty()) {
        log("Keine RAR-Dateien gefunden.", ANSI_YELLOW);
        m_processStepManager->setStep(tabID, ProcessStep::SysCommands);
        runNextStep();
        return;
    }

    QString unrarPath = m_config._unrarPath;
    if(unrarPath.isEmpty()) {
        logErr("UnRAR-Pfad nicht konfiguriert!");
        runNextStep();
        return;
    }

    connect(m_unrarManager, &UnrarManager::unrarFinished, this, [this, tabID](const QString &) {
        runNextStep();
    });
    connect(m_unrarManager, &UnrarManager::unrarProgress, this, &HeadlessApp::unrarProgressUpdate);

    m_unrarManager->startUnrar(jobs, m_config._unrar_user_internal, unrarPath);
}

void HeadlessApp::unrarProgressUpdate(const QString &tabID, const QString &fileName, int progress)
{
    log(QString("UnRAR %1: %2%").arg(fileName).arg(progress), ANSI_CYAN);
}

void HeadlessApp::startWebServer()
{
    if(m_webServerManager->isRunning()) return;

    // Print the webserver's own log lines (incl. the url:port it reports on start) to the terminal
    connect(m_webServerManager, &WebServerManager::logTextAdded, this, [this](const QString &text) {
        QString plain = text;
        plain.remove(QRegularExpression("<[^>]*>"));
        plain = plain.trimmed();
        if(!plain.isEmpty()) log(plain);
    });

    connect(m_webServerManager, &WebServerManager::xmlReceived, this, &HeadlessApp::handleIncomingSFDL);

    QString logArchiveHtml;
    m_webServerManager->setApi(new HeadlessApi(this, this));
    m_webServerManager->start(logArchiveHtml);
}

void HeadlessApp::stopWebServer()
{
    m_webServerManager->stop();
}

void HeadlessApp::handleIncomingSFDL(const QString &content, const QString &fileName)
{
    QString uploadPath = m_config._webserver_upload_path;
    QDir().mkpath(uploadPath);
    QFile f(uploadPath + "/" + fileName);
    if(f.open(QIODevice::WriteOnly)) {
        f.write(content.toUtf8());
        f.close();
        log("SFDL empfangen: " + fileName, ANSI_CYAN);
        // Record so the file watcher does not re-load this file as a duplicate session
        m_recentlyUploadedAt.insert(fileName, QDateTime::currentMSecsSinceEpoch());
        loadSFDL(uploadPath + "/" + fileName);
    }
}

// File watcher entry point with upload dedup: skip files that were just uploaded
// via /xml-api within the last 30 seconds (they are already being processed).
void HeadlessApp::onFileDetectedDedup(const QString &path)
{
    const QString name = QFileInfo(path).fileName();
    auto it = m_recentlyUploadedAt.constFind(name);
    if(it != m_recentlyUploadedAt.constEnd() && QDateTime::currentMSecsSinceEpoch() - it.value() < 30000) {
        return;
    }
    loadSFDL(path);
}

void HeadlessApp::startFileWatching()
{
    int interval = m_config._filewatcher_interval.toInt() * 1000;
    m_fileWatcherManager->start(m_config._filewatcher_path, ".sfdl", interval);
    connect(m_fileWatcherManager, &FileWatcherManager::fileDetected, this, &HeadlessApp::onFileDetectedDedup);
}

void HeadlessApp::runNextStep()
{
    QString tabID;
    for(auto it = m_tabInfos.constBegin(); it != m_tabInfos.constEnd(); ++it) {
        tabID = it.key();
        break;
    }

    // Mirror GUI runNextStep (sfdlsauger.cpp:2870): workflow guard + stop/pause check
    if(!m_processStepManager->hasWorkflow(tabID)) {
        m_processStepManager->createWorkflow(tabID);
    }

    if(m_processStepManager->isStopped(tabID)) {
        m_processStepManager->setStep(tabID, ProcessStep::Idle);
        m_processStepManager->removeWorkflow(tabID);
        return;
    }

    if(m_processStepManager->isPaused(tabID)) {
        return;
    }

    ProcessStep step = m_processStepManager->getStep(tabID);

    switch(step) {
    case ProcessStep::Idle:
        if(m_config._play_sound_finish) {
            // QSoundEffect would go here
        }
        m_processStepManager->setStep(tabID, ProcessStep::SpeedReport);
        runNextStep();
        break;
    case ProcessStep::SpeedReport:
        m_processStepManager->setStep(tabID, ProcessStep::SendNotifications);
        createSpeedreport(tabID);
        break;
    case ProcessStep::SendNotifications:
        m_processStepManager->setStep(tabID, ProcessStep::CrcCheck);
        sendNotifications(tabID);
        break;
    case ProcessStep::CrcCheck:
        if(m_config._crc32Check) {
            m_processStepManager->setStep(tabID, ProcessStep::SfvCheck);
            crc32Check(tabID);
        } else {
            m_processStepManager->setStep(tabID, ProcessStep::Unrar);
            runNextStep();
        }
        break;
    case ProcessStep::SfvCheck:
        if(m_config._crc32Check && m_config._sfvCheck) {
            m_processStepManager->setStep(tabID, ProcessStep::Unrar);
            sfvCheck(tabID);
        } else {
            m_processStepManager->setStep(tabID, ProcessStep::Unrar);
            runNextStep();
        }
        break;
    case ProcessStep::Unrar:
        if(m_config._unrarAutoEtract) {
            m_processStepManager->setStep(tabID, ProcessStep::UnrarAutoDeleteFiles);
            unrarFiles(tabID);
        } else {
            m_processStepManager->setStep(tabID, ProcessStep::SysCommands);
            runNextStep();
        }
        break;
    case ProcessStep::UnrarAutoDeleteFiles:
        m_processStepManager->setStep(tabID, ProcessStep::SysCommands);
        if(m_config._unrarAutoEtract && m_config._unrarAutoDelete) {
            unrarDeleteFiles(tabID);
        } else {
            runNextStep();
        }
        break;
    case ProcessStep::SysCommands:
        m_processStepManager->setStep(tabID, ProcessStep::ChkAllDownloads);
        startSystemCommands(tabID);
        break;
    case ProcessStep::ChkAllDownloads:
        m_processStepManager->setStep(tabID, ProcessStep::Finished);
        chkAllTabDownloadsAreDone(tabID);
        break;
    case ProcessStep::Finished:
        log("Alles fertig!", ANSI_GREEN);
        m_processStepManager->removeWorkflow(tabID);
        persistCompletedSessions();
        break;
    default:
        break;
    }
}

// Progress update helpers
void HeadlessApp::updateDownloadProgress(const QString &tabID, int row, qint64 bytesRead, qint64 totalBytes,
                                         bool overwriteTime, bool firstUpdate)
{
    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model) return;

    // Throttle: 250ms, but never drop the final 100% update
    static QMap<QString, qint64> lastUpdate;
    QString key = tabID + "|" + QString::number(row);
    qint64 now = QDateTime::currentMSecsSinceEpoch();
    bool isFinal = (totalBytes > 0 && bytesRead >= totalBytes);
    if(!overwriteTime && !isFinal && lastUpdate.value(key, 0) > 0 && now - lastUpdate.value(key) < 250) {
        return;
    }
    lastUpdate[key] = now;

    if (firstUpdate || model->data(model->index(row, DownloadColumn::Col_TimeStart)).toLongLong() == 0) {
        model->setRowTimeStart(row, now);
    }
    model->setRowTimeLast(row, now);

    int percent = totalBytes > 0 ? static_cast<int>(bytesRead * 100 / totalBytes) : 0;
    model->setRowProgress(row, bytesRead, totalBytes, percent);

    SessionStatusModel *statusModel = m_statusModels.value(tabID);
    if(statusModel) {
        statusModel->setBytesLoaded(QString::number(bytesRead));
    }
}

void HeadlessApp::updateChunkedDownloadProgress(const QString &tabID, int row, int chunkIndex, qint64 chunkRead, qint64 totalSize)
{
    // Accumulate chunk progress
    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model) return;

    qint64 totalRead = model->getFileBytesRead(row);
    updateDownloadProgress(tabID, row, totalRead, totalSize, false, false);
}

void HeadlessApp::onChunkFinished(const QString &tabID, int row, int chunkIndex)
{
    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model) return;

    int status = model->getFileStatusId(row);
    if(status == 2 || status == 3 || status == 9 || status == 10) {
        startDownload(tabID);
        return;
    }

    // Check remaining chunks
    int remaining = model->getRowCount();
    if(remaining > 0) {
        startDownload(tabID);
    }
}

void HeadlessApp::onSlotReleased(const QString &tabID)
{
    // A download slot was freed — start the next pending download for this tab
    startDownload(tabID);
}

void HeadlessApp::updateDownloadFileStatus(const QString &tabID, int row, const QString &msg, int status)
{
    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(model) model->setRowStatus(row, msg, status);
}

void HeadlessApp::downloadError(const QString &error)
{
    logErr(error);
}

// Session summary for the web API (mirrors SFDLSauger::apiHandle /api/sessions)
QJsonObject HeadlessApp::sessionSummary(const QString &id) const
{
    QJsonObject o;
    o.insert("id", id);
    o.insert("running", m_downloadManager->getTabDownloadCount(id) > 0);
    DownloadSessionModel *model = m_tabModels.value(id);
    if(model) {
        o.insert("fileCount", model->getRowCount());
        qint64 downloaded = model->getTotalDownloadedBytes();
        o.insert("downloadedBytes", static_cast<double>(downloaded));
        qint64 total = 0;
        for(int r = 0; r < model->getRowCount(); ++r) total += model->getFileSize(r);
        o.insert("totalBytes", static_cast<double>(total));
        int progress = total > 0 ? static_cast<int>(100.0 * downloaded / total) : 0;
        o.insert("progress", progress);
    }
    SessionStatusModel *sm = m_statusModels.value(id);
    if(sm) o.insert("statusText", sm->getStatusMsg());
    return o;
}

// Persist completed session names so they survive a restart and show up in the webgui listing
void HeadlessApp::persistCompletedSessions()
{
    QJsonArray arr;
    for(auto it = m_tabInfos.constBegin(); it != m_tabInfos.constEnd(); ++it) {
        if(it.value().persisted) continue; // don't re-persist entries that were loaded from disk
        QJsonObject o;
        o.insert("name", it.key());
        arr.append(o);
    }
    QFile f(m_config._downloadPath + "/.sessions.json");
    if(f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
    }
}

void HeadlessApp::loadPersistedSessions()
{
    QFile f(m_config._downloadPath + "/.sessions.json");
    if(!f.open(QIODevice::ReadOnly)) return;
    QJsonArray arr = QJsonDocument::fromJson(f.readAll()).array();
    for(const QJsonValue &v : arr) {
        QString name = v.toObject().value("name").toString();
        if(name.isEmpty() || m_tabInfos.contains(name)) continue;
        TabInfo ti;
        ti.name = name;
        ti.sessionId = g_sessionID++;
        ti.running = false;
        ti.persisted = true;
        m_tabInfos.insert(name, ti);
    }
}

// Web-API dispatcher
QByteArray HeadlessApp::apiHandle(const QString &method, const QString &path, const QString &body)
{
    Q_UNUSED(method);

    QStringList parts = path.split("/", Qt::SkipEmptyParts);

    if(parts.size() >= 2 && parts.at(0) == "api" && parts.at(1) == "config") {
        QJsonObject o;
        o.insert("devMode", m_config._devMode);
        return QJsonDocument(o).toJson(QJsonDocument::Compact);
    }

    if(parts.size() >= 2 && parts.at(0) == "api" && parts.at(1) == "sessions") {
        if(parts.size() == 2) {
            QJsonArray arr;
            for(auto it = m_tabInfos.constBegin(); it != m_tabInfos.constEnd(); ++it) {
                const QString id = it.key();
                QJsonObject o = sessionSummary(id);
                arr.append(o);
            }
            return QJsonDocument(arr).toJson(QJsonDocument::Compact);
        }

        QString id = parts.at(2);
        if(parts.size() == 3) {
            return QJsonDocument(sessionSummary(id)).toJson(QJsonDocument::Compact);
        }

        QString sub = parts.at(3);
        if(sub == "files") {
            DownloadSessionModel *model = m_tabModels.value(id);
            if(!model) return QByteArray("{\"error\":\"no model\"}");
            QJsonArray arr;
            for(int r = 0; r < model->getRowCount(); ++r) {
                QJsonObject o;
                o.insert("index", r);
                QString rawFtp = model->getFileFtpPath(r).split("|").first();
                QString relName = model->getFileDisplayName(r).split("|").first();
                QString ftpDir = rawFtp; ftpDir.replace('\\', '/');
                QString subPath = returnSubPath(ftpDir, id);
                QString relFromDownloadPath = id + "/" + (m_config._flatDownloads ? QString() : subPath) + "/" + relName;
                o.insert("ftpPath", rawFtp);
                o.insert("downloadPath", relFromDownloadPath);
                o.insert("fileName", relName);
                o.insert("sizeBytes", static_cast<double>(model->getFileSize(r)));
                o.insert("sizeHuman", model->data(model->index(r, DownloadColumn::Col_SizeHuman), Qt::DisplayRole).toString());
                o.insert("checked", model->isFileChecked(r));
                o.insert("progress", model->data(model->index(r, DownloadColumn::Col_ProgressBar), Qt::DisplayRole).toInt());
                o.insert("statusMsg", model->data(model->index(r, DownloadColumn::Col_StatusMsg), Qt::DisplayRole).toString());
                o.insert("statusId", model->getFileStatusId(r));
                o.insert("speed", model->data(model->index(r, DownloadColumn::Col_Speed), Qt::DisplayRole).toString());
                o.insert("bytesRead", static_cast<double>(model->getFileBytesRead(r)));
                o.insert("crc32", model->getFileCrc32(r));
                o.insert("sfv", model->getFileSfv(r));
                arr.append(o);
            }
            return QJsonDocument(arr).toJson(QJsonDocument::Compact);
        }
        if(sub == "status") {
            SessionStatusModel *sm = m_statusModels.value(id);
            if(!sm) return QByteArray("{\"error\":\"no status model\"}");
            QJsonObject o;
            o.insert("id", sm->getId());
            o.insert("downloadName", sm->getDownloadName());
            o.insert("host", sm->getHost());
            o.insert("port", sm->getPort());
            o.insert("user", sm->getUser());
            o.insert("pass", sm->getPass());
            o.insert("totalBytesRaw", sm->getTotalBytesRaw());
            o.insert("totalBytesHuman", sm->getTotalBytesHuman());
            o.insert("loadedBytesRaw", sm->getLoadedBytesRaw());
            o.insert("loadedBytesHuman", sm->getLoadedBytesHuman());
            o.insert("statusMsg", sm->getStatusMsg());
            o.insert("statusId", sm->getStatusId());
            o.insert("timeStart", sm->getTimeStart());
            o.insert("timeLast", sm->getTimeLast());
            o.insert("speed", sm->getSpeed());
            o.insert("timeTotal", sm->getTimeTotal());
            o.insert("timeStop", sm->getTimeStop());
            o.insert("resume", sm->getResume());
            o.insert("sfdlFullPath", sm->getSfdlFullPath());
            return QJsonDocument(o).toJson(QJsonDocument::Compact);
        }
        if(sub == "data") {
            SessionDataModel *dm = m_dataModels.value(id);
            if(!dm) return QByteArray("{\"error\":\"no data model\"}");
            QJsonArray arr;
            for(int r = 0; r < dm->rowCount(); ++r) {
                if(dm->isRowHidden(r)) continue;
                QJsonObject o;
                o.insert("key", dm->data(dm->index(r, 0)).toString());
                o.insert("value", dm->data(dm->index(r, 1)).toString());
                arr.append(o);
            }
            return QJsonDocument(arr).toJson(QJsonDocument::Compact);
        }

        if(sub == "checkboxes" && method == "POST") {
            QJsonObject req = QJsonDocument::fromJson(body.toUtf8()).object();
            DownloadSessionModel *model = m_tabModels.value(id);
            if(!model) return QByteArray("{\"error\":\"no model\"}");
            if(req.contains("all")) {
                bool all = req.value("all").toBool();
                for(int r = 0; r < model->getRowCount(); ++r) model->setRowChecked(r, all);
            } else {
                QJsonObject rows = req.value("rows").toObject();
                for(auto it = rows.constBegin(); it != rows.constEnd(); ++it)
                    model->setRowChecked(it.key().toInt(), it.value().toBool());
            }
            return QByteArray("{\"ok\":true}");
        }
        if(sub == "stop" && method == "POST") {
            // Mirror the GUI's stopDownload: mark the tab stopped, abort running workers,
            // release slots, clear resume sessions, and reset aborted rows to status 9
            // ("User Abbruch") so a later start resumes them instead of skipping ahead.
            m_downloadManager->setPendingRestart(id, false);
            m_downloadManager->setTabStopped(id, true);
            log(id + ": Download abgebrochen!", ANSI_RED);
            m_downloadManager->stopDownloads(id);

            DownloadSessionModel *model = m_tabModels.value(id);
            if(model) {
                for(int r = 0; r < model->getRowCount(); ++r) {
                    if(m_downloadManager->rowHasActiveWorker(id, r)) {
                        model->setRowStatus(r, "User Abbruch!", 9);
                    }
                }
            }
            const QString prefix = id + "|";
            m_downloadManager->clearRowSessionsByPrefix(prefix);
            m_downloadManager->clearLastRowUpdatesByPrefix(prefix);
            return QByteArray("{\"ok\":true}");
        }
        if(sub == "close" && method == "POST") {
            m_tabInfos.remove(id);
            m_tabModels.remove(id);
            m_statusModels.remove(id);
            m_dataModels.remove(id);
            emit tabChanged();
            return QByteArray("{\"ok\":true}");
        }

        const QString action = parts.at(3);
        if(action == "start" && method == "POST") {
            m_downloadManager->clearTabStopped(id);
            startDownload(id, true);
            return QByteArray("{\"ok\":true}");
        }
    }

    return QByteArray("{\"error\":\"unknown endpoint\"}");
}
// --- QML bridge accessors for the mobile variant ---
QStringList HeadlessApp::tabIds() const { return m_tabModels.keys(); }
QObject *HeadlessApp::modelForTab(const QString &tab) { return m_tabModels.value(tab, nullptr); }
QObject *HeadlessApp::statusModelForTab(const QString &tab) { return m_statusModels.value(tab, nullptr); }
QObject *HeadlessApp::dataModelForTab(const QString &tab) { return m_dataModels.value(tab, nullptr); }

// In headlessapp.cpp ganz unten ersetzen/hinzufügen:
bool HeadlessApp::isTabRunning(const QString &tab) const {
    if (!m_downloadManager || tab.isEmpty()) return false;
    return m_downloadManager->getTabDownloadCount(tab) > 0 && !m_downloadManager->isTabStopped(tab);
}

bool HeadlessApp::isTabCompleted(const QString &tab) const {
    DownloadSessionModel *model = m_tabModels.value(tab, nullptr);
    if (!model || model->getRowCount() == 0) return false;

    bool hasCheckedFiles = false;
    for (int r = 0; r < model->getRowCount(); ++r) {
        if (!model->isFileChecked(r)) continue;
        hasCheckedFiles = true;
        if (model->getFileStatusId(r) != 10) {
            return false; // Mindestens eine ausgewählte Datei ist noch nicht fertig
        }
    }
    return hasCheckedFiles;
}

void HeadlessApp::startTab(const QString &tab) {
    if (!m_downloadManager || tab.isEmpty()) return;
    m_downloadManager->setPendingRestart(tab, false);
    m_downloadManager->clearTabStopped(tab);
    startDownload(tab, true);
    emit tabChanged(); // Informiert QML, dass der Tab jetzt läuft
}

void HeadlessApp::stopTab(const QString &tab) {
    if (!m_downloadManager || tab.isEmpty()) return;

    m_downloadManager->setPendingRestart(tab, false);
    m_downloadManager->setTabStopped(tab, true);
    log(tab + ": Download abgebrochen!", ANSI_RED);
    m_downloadManager->stopDownloads(tab);

    DownloadSessionModel *model = m_tabModels.value(tab);
    if (model) {
        for (int r = 0; r < model->getRowCount(); ++r) {
            int st = model->getFileStatusId(r);
            if (m_downloadManager->rowHasActiveWorker(tab, r) || (st != 10 && st != 0 && st != 9)) {
                model->setRowStatus(r, "User Abbruch!", 9);
            }
        }
    }

    const QString prefix = tab + "|";
    m_downloadManager->clearRowSessionsByPrefix(prefix);
    m_downloadManager->clearLastRowUpdatesByPrefix(prefix);
    emit tabChanged();
}
