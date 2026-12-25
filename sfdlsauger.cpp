#include "sfdl.h"
#include "ftplistfiles.h"
#include "sfdlsauger.h"
#include <QSharedPointer>
#include <QGuiApplication>
#include <QTimer>
#include <utility>
#include "ui_sfdlsauger.h"
#include "commandworker.h"
#include "progressbardlegate.h"
#include "sessionstatusmodel.h"
#include "sessiondatamodel.h"

SFDLSauger::SFDLSauger(QWidget *parent) : QMainWindow(parent), ui(new Ui::SFDLSauger)
{
    qRegisterMetaType<QString>("QString");
    ui->setupUi(this);
    ui->splitter->setProperty("role", "mainSplitter");
    setAcceptDrops(true);
    loadWindowStatus();

    logsWindow = new LiveLogs();
    infoWindow = new About(this);
    settingsWindow = new Settings(this);

    logsText = new QTextEdit();
    logsText->setReadOnly(true);
    logsText->setAcceptDrops(false);
    logsText->setTextInteractionFlags(Qt::NoTextInteraction);
    addLogText("SFDLSauger Pro v" + QString(APP_VERSION) + tr(" geladen und bereit!"));

    m_ftpClientLauncher = new FtpClientLauncher(this);
    m_speedReportGenerator = new SpeedReportGenerator(this);

    m_systemCommandManager = new SystemCommandManager(this);
    connect(m_systemCommandManager, &SystemCommandManager::commandStarted, this, [this](QString name) {
        addLogText(tr("Starte Befehl: ") + name);
    });
    connect(m_systemCommandManager, &SystemCommandManager::logOutput, this, [this](QString output) {
        addLogText(tr("Konsole: ") + output.trimmed());
    });
    connect(m_systemCommandManager, &SystemCommandManager::allCommandsFinished, this, [this](const QString& tabId, bool executed) {
        if (executed) addLogText(QString("[%1] ").arg(tabId) + tr("Alle Systembefehle abgearbeitet."));
    });

    m_fileCleanupManager = new FileCleanupManager(this);
    connect(settingsWindow, SIGNAL(sendLogText(QString)), this, SLOT(addLogText(QString)));

    connect(settingsWindow, &Settings::requestStartMonitoring, this, &SFDLSauger::startFileWatching);
    connect(settingsWindow, &Settings::requestStopMonitoring, this, &SFDLSauger::stopFileWatching);
    connect(settingsWindow, &Settings::requestSettingsUpdate, this, &SFDLSauger::updateFileWatching);

    connect(settingsWindow, SIGNAL(webserverStartStop()), this, SLOT(stopWebServer()));
    connect(this, SIGNAL(webServerStatusChanged(bool)), settingsWindow, SLOT(updateButtonText(bool)));

    finishSound = new QSoundEffect(this);
    finishSound->setSource(QUrl::fromLocalFile(":/snd/done.wav"));
    finishSound->setVolume(0.9f);

    ircChatWindow = new chatIRC();
    ircChatWindow->setWindowTitle("IRC Chat");
    ircChatWindow->setObjectName("IRCChat");
    ircChatWindow->setWindowFlags(ircChatWindow->windowFlags() & ~Qt::WindowContextHelpButtonHint | Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint);
    ircChatWindow->setSizeGripEnabled(true);
    connect(ircChatWindow, SIGNAL(sendLogText(QString)), this, SLOT(addLogText(QString)));

    ui->textEdit->installEventFilter(this);
    ui->textEdit->setReadOnly(true);
    ui->textEdit->setTextInteractionFlags(Qt::NoTextInteraction);
    ui->textEdit->setLineWrapMode(QTextEdit::NoWrap);
    ui->textEdit->setContextMenuPolicy(Qt::CustomContextMenu);
    ui->textEdit->viewport()->setCursor(Qt::ArrowCursor);
    ui->textEdit->setUndoRedoEnabled(false);
    ui->textEdit->document()->setUndoRedoEnabled(false);
    ui->textEdit->setAcceptDrops(false);
    ui->textEdit->setMouseTracking(true);
    ui->textEdit->viewport()->setMouseTracking(true);
    ui->textEdit->document()->setMaximumBlockCount(2000);
    logsText->document()->setMaximumBlockCount(2000);

    m_logFlushTimer = new QTimer(this);
    m_logFlushTimer->setInterval(100);
    connect(m_logFlushTimer, &QTimer::timeout, this, &SFDLSauger::flushLogBuffer);
    m_logFlushTimer->start();

    connect(ui->textEdit, SIGNAL(customContextMenuRequested(QPoint)), this, SLOT(showLogMenu(QPoint)));
    connect(this, &SFDLSauger::logAdded, logsWindow, &LiveLogs::addLogText);
    connect(logsWindow, SIGNAL(sendLogText(QString)), this, SLOT(addLogText(QString)));

    m_notifier = new NotificationClient(settingsWindow, this);
    connect(m_notifier, SIGNAL(sendLogText(QString)), this, SLOT(addLogText(QString)));
    settingsWindow->setNotificationSystem(m_notifier);

    if(QSystemTrayIcon::isSystemTrayAvailable())
    {
        icon = new QSystemTrayIcon(this);
        icon->setIcon(QIcon(":/gfx/icon.png"));
        icon->setToolTip(tr("SFDLSauger Pro"));
        icon->show();

        auto menu = new QMenu(this);
        icon->setContextMenu(menu);

        auto quitAction = new QAction(tr("Beenden"), this);
        quitAction->setIcon(QIcon(":/gfx/quit.png"));
        connect(quitAction, &QAction::triggered, this, [this]() {
            m_forceQuit = true;
            qApp->quit();
        });
        menu->addAction(quitAction);
    }

    QShortcut *keyDevMode = new QShortcut(this);
    keyDevMode->setKey(Qt::CTRL | Qt::ALT | Qt::Key_D);
    connect(keyDevMode, SIGNAL(activated()), this, SLOT(devModeSwitch()));
    if(settingsWindow->_devMode) { addLogText(tr("<b><i>Pro Modus aktiv!</i></b>")); }

    m_taskbarProgress = new TaskbarProgressManager(this);

    m_crcSfvManager = new CrcSfvManager(g_maxCRC32, this);
    connect(m_crcSfvManager, &CrcSfvManager::crcCalculated, this, &SFDLSauger::updateCRC32);
    connect(m_crcSfvManager, &CrcSfvManager::allTasksDone, this, &SFDLSauger::onCrcAllTasksDone);

    m_unrarManager = new UnrarManager(this);
    connect(m_unrarManager, &UnrarManager::unrarProgress, this, [this](const QString &tabId, const QString &fileName, int progress) {
        unrarProgressUpdate(tabId, fileName, progress);
    });
    connect(m_unrarManager, &UnrarManager::unrarFinished, this, [this](const QString &tabId) {
        runNextStep(tabId);
    });

    m_downloadManager = new DownloadManager(this);

    m_processStepManager = new ProcessStepManager(this);
    connect(m_processStepManager, &ProcessStepManager::executeSpeedReport, this, [this](const QString &tabId) {
        createSpeedreport(tabId);
        runNextStep(tabId);
    });
    connect(m_processStepManager, &ProcessStepManager::executeSendNotifications, this, [this](const QString &tabId) {
        sendNotifications(tabId);
        runNextStep(tabId);
    });
    connect(m_processStepManager, &ProcessStepManager::executeCrcCheck, this, [this](const QString &tabId) {
        crc32Check(tabId);
    });
    connect(m_processStepManager, &ProcessStepManager::executeSfvCheck, this, [this](const QString &tabId) {
        sfvCheck(tabId);
    });
    connect(m_processStepManager, &ProcessStepManager::executeUnrar, this, [this](const QString &tabId) {
        unrarFiles(tabId);
    });
    connect(m_processStepManager, &ProcessStepManager::executeUnrarAutoDeleteFiles, this, [this](const QString &tabId) {
        unrarDeleteFiles(tabId);
    });
    connect(m_processStepManager, &ProcessStepManager::executeSysCommands, this, [this](const QString &tabId) {
        startSystemCommands(tabId);
    });
    connect(m_processStepManager, &ProcessStepManager::executeChkAllDownloads, this, [this](const QString &tabId) {
        chkAllTabDownloadsAreDone();
    });
    connect(m_processStepManager, &ProcessStepManager::workflowFinished, this, [this](const QString &tabId) {
        addLogText(tabId + tr(": Alle Aufgaben abgeschlossen!"));
    });
    connect(m_downloadManager, &DownloadManager::downloadProgress, this, &SFDLSauger::updateDownloadProgress);
    connect(m_downloadManager, &DownloadManager::fileStatusChanged, this, &SFDLSauger::updateDownloadFileStatus);
    connect(m_downloadManager, &DownloadManager::chunkedDownloadProgress, this, &SFDLSauger::updateChunkedDownloadProgress);
    connect(m_downloadManager, &DownloadManager::chunkFinished, this, &SFDLSauger::onChunkFinished);
    connect(m_downloadManager, &DownloadManager::downloadErrorOccurred, this, &SFDLSauger::downloadError);

    m_api = new GuiApi(this, this);
    m_webServerManager = new WebServerManager(settingsWindow, this);
    connect(m_webServerManager, &WebServerManager::xmlReceived, this, &SFDLSauger::handleIncomingSFDL);
    connect(m_webServerManager, &WebServerManager::logTextAdded, this, &SFDLSauger::addLogText);
    connect(this, &SFDLSauger::webLogAdded, m_webServerManager, &WebServerManager::forwardAppLog);
    connect(m_webServerManager, &WebServerManager::statusChanged, settingsWindow, &Settings::updateButtonText);

    m_fileWatcherManager = new FileWatcherManager(settingsWindow, this);
    connect(m_fileWatcherManager, &FileWatcherManager::fileDetected, this, &SFDLSauger::loadSFDL);

    if(settingsWindow->_filewatcher == true && !settingsWindow->_filewatcher_path.isEmpty())
    {
        startFileWatching();
        QString fileUrl = QUrl::fromLocalFile(settingsWindow->_filewatcher_path).toString();
        QString link = QString("<a href=\"%1\" style=\"color: #4CAF50;\">%1</a>").arg(fileUrl);
        addLogText(tr("[SFDL] ") + link + tr(" wird auf neue SFDL Dateien (alle ") + settingsWindow->_filewatcher_interval +  tr(" Sekunden) überwacht!"));
    }

    if(settingsWindow->_webserver_autostart) startWebServer();
}

SFDLSauger::~SFDLSauger()
{
    saveWindowStatus();

    if(logsWindow) delete logsWindow;
    if(ircChatWindow) delete ircChatWindow;
    if(logsText) delete logsText;

    m_fileWatcherManager->stop();
    m_crcSfvManager->stopAll();
    m_unrarManager->stopAll();

    delete ui;
}

void SFDLSauger::saveWindowStatus()
{
    QSettings config(QSettings::IniFormat, QSettings::UserScope, "SFDLSaugerPro", "config");
    config.beginGroup("window");
    config.setValue("position", this->geometry());
    config.setValue("maximized", this->isMaximized());
    config.setValue("hidelogs", ui->textEdit->isHidden());
    config.endGroup();
}

void SFDLSauger::loadWindowStatus()
{
    QSettings config(QSettings::IniFormat, QSettings::UserScope, "SFDLSaugerPro", "config");
    QScreen *screen = QGuiApplication::primaryScreen();

    int screenWidth = screen->size().width();
    int screenHeight = screen->size().height();
    QSize windowSize = size();
    int x = (screenWidth - windowSize.width()) / 2;
    int y = (screenHeight - windowSize.height()) / 2 - 30;

    config.beginGroup("window");
    QVariant maximized = config.value("maximized").value<QString>();

    if(maximized.toString() == "true")
    {
        this->showMaximized();
    }
    else
    {
        QRect thisRect = config.value("position", QRect(QPoint(x,y),QSize(1024,768))).toRect();
        setGeometry(thisRect);
    }

    bool hideLogs = config.value("hidelogs").toBool();
    if(hideLogs)
    {
        ui->textEdit->setHidden(hideLogs);
        ui->actionLogs_anzeigen->setChecked(0);
    }
    config.endGroup();
}

void SFDLSauger::devModeSwitch()
{
    if(settingsWindow->_devMode)
    {
        settingsWindow->_devMode = false;
        MsgWarning("SFDLSauger Pro", tr("Pro Modus deaktiviert!"));
    }
    else
    {
        settingsWindow->_devMode = true;
        MsgWarning("SFDLSauger Pro", tr("Pro Modus aktiviert!"));
    }
}

void SFDLSauger::addLogText(QString txt)
{
    txt.replace(QRegularExpression(R"(\r\n|\n|\r)"), " ");
    txt.replace(QRegularExpression(R"(<br\s*/?\s*>\s*(?:<br\s*/?\s*>)+)",
                                   QRegularExpression::CaseInsensitiveOption), "<br />");

    txt = txt.trimmed();
    if (txt.startsWith("<br", Qt::CaseInsensitive))
        txt.remove(QRegularExpression(R"(^<br\s*/?\s*>)", QRegularExpression::CaseInsensitiveOption));
    if (txt.endsWith("<br>", Qt::CaseInsensitive) || txt.endsWith("<br/>", Qt::CaseInsensitive) || txt.endsWith("<br />", Qt::CaseInsensitive))
        txt.chop(txt.endsWith("<br />") ? 6 : (txt.endsWith("<br/>") ? 5 : 4));

    const QString dateNtime = QDateTime::currentDateTime().toString("dd-MM-yyyy hh:mm:ss");
    const QString htmlLine = QStringLiteral("<font color=\"grey\">[%1]</font> %2<br />").arg(dateNtime, txt);

    m_logBuffer.append(htmlLine);

    emit logAdded(htmlLine);
    emit webLogAdded(htmlLine);
}

void SFDLSauger::flushLogBuffer()
{
    if (m_logBuffer.isEmpty()) return;

    const QString batchHtml = m_logBuffer.join(QString());
    m_logBuffer.clear();

    logsText->moveCursor(QTextCursor::End);
    logsText->insertHtml(batchHtml);

    ui->textEdit->moveCursor(QTextCursor::End);
    ui->textEdit->insertHtml(batchHtml);

    ui->textEdit->verticalScrollBar()->setValue(ui->textEdit->verticalScrollBar()->maximum());
}

void SFDLSauger::openFileExplorer()
{
    QString id = ui->tabWidget->tabToolTip(ui->tabWidget->currentIndex());
    QString path = settingsWindow->_downloadPath + id;

    QDir pahtDir(path);
    if(pahtDir.exists()) QDesktopServices::openUrl(QUrl(path));
    else MsgWarning(id, "[" + path + "] " + tr("Existiert (noch) nicht!"));
}

void SFDLSauger::swapStartStopButton(QString id)
{
    QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(id);
    QToolBar *widget2 = widget1->findChild<QToolBar *>("toolbar");
    QToolButton *btn = widget2->findChild<QToolButton *>("toolStart");
    if(btn)
    {
        QAction *act = btn->defaultAction();
        bool running = !act->property("isRunning").toBool();
        if(running)
        {
            act->setProperty("isRunning", true);
            act->setIcon(QIcon(":/gfx/stop.png"));
            act->setToolTip(tr("Stop Download"));
        }
        else
        {
            act->setProperty("isRunning", false);
            act->setIcon(QIcon(":/gfx/start.png"));
            act->setToolTip(tr("Start Download"));
        }
    }
}

void SFDLSauger::disableStartStopButton(QString id)
{
    QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(id);
    QToolBar *widget2 = widget1->findChild<QToolBar *>("toolbar");
    QToolButton *widget3 = widget2->findChild<QToolButton *>("toolStart");
    widget3->setDisabled(1);
}

void SFDLSauger::startDownloadButton()
{
    QString id = ui->tabWidget->tabToolTip(ui->tabWidget->currentIndex());
    if(m_downloadManager->getTabDownloadCount(id) > 0)
    {
        stopDownload();
        swapStartStopButton(id);
        return;
    }

    addLogText(id + tr(": Starte Download ..."));
    m_downloadManager->clearTabStopped(id);
    swapStartStopButton(id);
    changeCHKBOX(id, true);
    startDownload(id, true);
}

void SFDLSauger::MsgWarning(QString label, QString text) { QMessageBox::warning(this, label, text); }

QString SFDLSauger::seconds_to_DHMS(int duration)
{
    int seconds = duration % 60;
    duration /= 60;
    int minutes = duration % 60;
    duration /= 60;
    int hours = duration % 24;
    int days = duration / 24;

    if (days == 0 && hours == 0 && minutes == 0)
        return QString("%1s").arg(seconds, 2, 10, QChar('0'));
    else if (days == 0 && hours == 0)
        return QString("%1m %2s").arg(minutes, 2, 10, QChar('0')).arg(seconds, 2, 10, QChar('0'));
    else if (days == 0)
        return QString("%1h %2m %3s").arg(hours, 2, 10, QChar('0')).arg(minutes, 2, 10, QChar('0')).arg(seconds, 2, 10, QChar('0'));
    else
        return QString("%1d %2h %3m %4s").arg(days).arg(hours, 2, 10, QChar('0')).arg(minutes, 2, 10, QChar('0')).arg(seconds, 2, 10, QChar('0'));
}

QString SFDLSauger::bytes2Human(double filesize) { return Settings::formatBytes(filesize); }

void SFDLSauger::dragEnterEvent(QDragEnterEvent *e) { if(e->mimeData()->hasUrls()) e->acceptProposedAction(); }

void SFDLSauger::dropEvent(QDropEvent *e)
{
    foreach(const QUrl &url, e->mimeData()->urls()) loadSFDL(url.toLocalFile());
}

void SFDLSauger::closeEvent(QCloseEvent *e)
{
    if(m_forceQuit) { e->accept(); return; }
    e->ignore();
    quitApp();
}

void SFDLSauger::quitApp()
{
    QMessageBox::StandardButton reply = QMessageBox::question(this, "SFDLSauger Pro", "SFDLSauger Pro " + tr("wirklich beenden?"), QMessageBox::Yes | QMessageBox::No);
    if(reply == QMessageBox::Yes)
    {
        m_forceQuit = true;
        qApp->quit();
    }
}

void SFDLSauger::loadSFDL(QString file)
{
    addLogText(file + tr(" wird verarbeitet!"));
    auto sfdlFile = new sfdl();
    auto thread = new QThread;
    sfdlFile->setSFDL(file, settingsWindow->_sfdlPasswords);
    sfdlFile->moveToThread(thread);

    connect(sfdlFile, SIGNAL(sendSFDLData(QStringList,QStringList)), this, SLOT(chkSFDLData(QStringList,QStringList)));
    connect(sfdlFile, SIGNAL(sendWarning(QString,QString)), this, SLOT(MsgWarning(QString,QString)));
    connect(sfdlFile, SIGNAL(sendLogText(QString)), this, SLOT(addLogText(QString)));
    connect(thread, &QThread::started, sfdlFile, &sfdl::readSFDL);
    connect(sfdlFile, &sfdl::finished, thread, &QThread::quit);
    connect(sfdlFile, &QObject::destroyed, thread, &QObject::deleteLater);
    connect(thread, &QThread::finished, sfdlFile, &QObject::deleteLater);
    thread->start();
}

void SFDLSauger::loadSFDLConsol(int instanceId, QByteArray message)
{
    Q_UNUSED(instanceId);
    QStringList arguments = QString(message).split("|");
    arguments.removeFirst();
    arguments.removeAll(QString(""));
    foreach(QString s, arguments) { if(QFileInfo::exists(s)) loadSFDL(s); }
}

void SFDLSauger::chkSFDLData(QStringList data, QStringList files)
{
    if(!files.count())
    {
        addLogText(data.at(1).split("|").at(1) + tr(": Lade FTP-Inhaltsverzeichnis ..."));
        auto listFTP = new FTPListFiles;
        auto thread = new QThread;

        connect(listFTP, SIGNAL(sendWarning(QString,QString)), this, SLOT(MsgWarning(QString,QString)));
        connect(listFTP, SIGNAL(sendLogText(QString)), this, SLOT(addLogText(QString)));
        connect(listFTP, SIGNAL(sendFTPData(QStringList,QStringList)), this, SLOT(getSFDLData(QStringList,QStringList)));

        const QString ftpHost = data.at(7).split("|").at(1);
        const int ftpPort = data.at(8).split("|").at(1).toInt();
        const QString ftpUser = data.at(9).split("|").at(1);
        const QString ftpPass = data.at(10).split("|").at(1);
        const QString ftpPath = data.at(21).split("|").at(1);

        listFTP->moveToThread(thread);
        connect(thread, &QThread::started, listFTP, [=]() {
            listFTP->ftpList(ftpHost, ftpPort, ftpUser, ftpPass, ftpPath,
                             settingsWindow->_ftpProxyHost, settingsWindow->_ftpProxyPort,
                             settingsWindow->_ftpProxyUser, settingsWindow->_ftpProxyPass,
                             data, settingsWindow->_ftpTimeout, settingsWindow->_ftpDebug,
                             settingsWindow->_ftpTimeoutTransfer);
            thread->quit();
        });
        connect(thread, &QThread::finished, listFTP, &QObject::deleteLater);
        connect(thread, &QThread::finished, thread, &QObject::deleteLater);
        thread->start();
    }
    else getSFDLData(data, files);
}

void SFDLSauger::getSFDLData(QStringList data, QStringList files)
{
    if(data.count() == 0) return;

    QString tabName = checkSameDownloads(data.at(1).split("|").at(1));
    int dataid = addTab(tabName);
    QWidget *widget = ui->tabWidget->widget(dataid);

    QTableView *status_tbl = widget->findChild<QTableView *>("status");
    QTableView *data_tbl = widget->findChild<QTableView *>("data");
    QTableView *file_tbl = widget->findChild<QTableView *>("files");
    if(!status_tbl || !data_tbl || !file_tbl) return;

    DownloadSessionModel *model = new DownloadSessionModel(this);
    m_tabModels.insert(tabName, model);

    file_tbl->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(file_tbl, &QTableView::customContextMenuRequested, this, [this, file_tbl](const QPoint& pos) {
        QMenu *menu = new QMenu(file_tbl);
        QAction *selectAll = menu->addAction(tr("Alle auswählen"));
        QAction *deselectAll = menu->addAction(tr("Alle abwählen"));

        connect(selectAll, &QAction::triggered, [file_tbl]() {
            DownloadSessionModel *m = qobject_cast<DownloadSessionModel*>(file_tbl->model());
            if(!m) return;
            for(int i = 0; i < m->rowCount(); i++) m->setRowChecked(i, true);
        });

        connect(deselectAll, &QAction::triggered, [file_tbl]() {
            DownloadSessionModel *m = qobject_cast<DownloadSessionModel*>(file_tbl->model());
            if(!m) return;
            for(int i = 0; i < m->rowCount(); i++) m->setRowChecked(i, false);
        });

        menu->exec(file_tbl->viewport()->mapToGlobal(pos));
    });

    connect(file_tbl->horizontalHeader(), &QHeaderView::sectionDoubleClicked, this, [file_tbl](int logicalIndex) {
        if(logicalIndex != 0) return;
        DownloadSessionModel *m = qobject_cast<DownloadSessionModel*>(file_tbl->model());
        if(!m || m->rowCount() == 0) return;

        bool allChecked = true;
        for(int i = 0; i < m->rowCount(); i++) {
            if(!m->isFileChecked(i)) { allChecked = false; break; }
        }
        for(int i = 0; i < m->rowCount(); i++) m->setRowChecked(i, !allChecked);
    });

    DownloadSessionInfo sessionInfo;
    sessionInfo.sessionId = g_sessionID++;
    sessionInfo.downloadName = tabName;
    sessionInfo.host = data.at(7).split("|").at(1);
    sessionInfo.port = data.at(8).split("|").at(1);
    sessionInfo.user = data.at(9).split("|").at(1);
    sessionInfo.pass = data.at(10).split("|").at(1);
    sessionInfo.sfdlFullPath = data.at(0).split("|").at(1);
    model->setSessionInfo(sessionInfo);

    SessionStatusModel *statusModel = new SessionStatusModel(this);
    m_statusModels.insert(tabName, statusModel);
    SessionDataModel *dataModel = new SessionDataModel(this);
    m_dataModels.insert(tabName, dataModel);

    DownloadSessionInfo info = model->sessionInfo();
    statusModel->setTotalSizeFields(QString::number(info.totalSizeBytes), bytes2Human(info.totalSizeBytes));
    statusModel->setStatus(info.statusMsg, QString::number(info.statusId));
    statusModel->setTotalSizeRaw(QString::number(info.totalSizeBytes));
    statusModel->setTotalSizeHuman(bytes2Human(info.totalSizeBytes));
    statusModel->setSfdlFullPath(info.sfdlFullPath);
    statusModel->setDownloadName(info.downloadName);
    statusModel->setHost(info.host);
    statusModel->setPort(info.port);
    statusModel->setUser(info.user);
    statusModel->setPass(info.pass);

    status_tbl->setModel(statusModel);
    status_tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    status_tbl->setSelectionMode(QAbstractItemView::NoSelection);
    status_tbl->setShowGrid(true);
    status_tbl->verticalHeader()->hide();
    status_tbl->setAlternatingRowColors(false);
    status_tbl->setMaximumHeight(55);
    status_tbl->horizontalHeader()->setSectionResizeMode(SessionStatusModel::Col_DownloadName, QHeaderView::Stretch);
    status_tbl->horizontalScrollBar()->setDisabled(1);
    status_tbl->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    status_tbl->setHidden(1);

    if(settingsWindow->_devMode)
    {
#ifdef QT_DEBUG
        status_tbl->setHidden(0);
        status_tbl->setVisible(1);
#endif
    }

    QList<QPair<QString, QString>> dataPairs;
    for(const QString &entry : data) {
        QStringList parts = entry.split("|");
        if(parts.size() >= 2) dataPairs.append(qMakePair(parts.at(0), parts.at(1)));
    }
    dataModel->setDataList(dataPairs);
    dataModel->setTotalDownloadSize(QString::number(info.totalSizeBytes), bytes2Human(info.totalSizeBytes));

    data_tbl->setModel(dataModel);
    data_tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    data_tbl->setSelectionMode(QAbstractItemView::SingleSelection);
    data_tbl->setSelectionBehavior(QAbstractItemView::SelectRows);
    data_tbl->setShowGrid(false);
    data_tbl->horizontalHeader()->hide();
    data_tbl->verticalHeader()->hide();
    data_tbl->setAlternatingRowColors(true);
    data_tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    data_tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);

    if(!settingsWindow->_devMode)
    {
        dataModel->setRowHidden(7, true);
        dataModel->setRowHidden(8, true);
        dataModel->setRowHidden(9, true);
        dataModel->setRowHidden(10, true);
        dataModel->setRowHidden(21, true);
    }
    data_tbl->setHidden(1);

    file_tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    file_tbl->verticalHeader()->hide();
    file_tbl->setEditTriggers(QAbstractItemView::NoEditTriggers);
    file_tbl->setSelectionMode(QAbstractItemView::SingleSelection);
    file_tbl->setSelectionBehavior(QAbstractItemView::SelectRows);
    file_tbl->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);

    connect(file_tbl, SIGNAL(doubleClicked(QModelIndex)), this, SLOT(fileTableDoubleClicked(QModelIndex)));

    qlonglong totalDownloadSize = 0;
    file_tbl->setDisabled(1);

    for(int i = 0; i < files.count(); i++)
    {
        QString filePathSplit = files.at(i).split("|").at(0);
        qint16 pos = filePathSplit.lastIndexOf(QChar('/'));
        QString f3 = filePathSplit.mid(pos);
        if(f3.startsWith("/")) f3.remove(0, 1);

        bool exludeFile = false;
        QStringList excludeFiles = settingsWindow->_excludeFilesFromDownload;
        for(int j = 0; j < excludeFiles.size(); j++)
        {
            QRegularExpression regex(QRegularExpression::escape(excludeFiles.at(j)), QRegularExpression::CaseInsensitiveOption);
            if(regex.match(f3).hasMatch()) { exludeFile = true; break; }
        }

        QString dlFileNameWithSub = removeDuplicateSlashes(returnSubPath(filePathSplit, tabName));
        if(dlFileNameWithSub.isEmpty()) dlFileNameWithSub = f3;

        qint64 fileSize = files.at(i).split("|").at(1).toLongLong();
        totalDownloadSize += fileSize;
        model->addFileRow(filePathSplit, dlFileNameWithSub, fileSize, !exludeFile);
    }

    file_tbl->setModel(model);

    ProgressBarDelegate *progressDelegate = new ProgressBarDelegate(widget);
    progressDelegate->setColumn(Col_ProgressBar);
    file_tbl->setItemDelegateForColumn(Col_ProgressBar, progressDelegate);

    for(int i = 0; i < model->rowCount(); i++) {
        model->setRowSizeHuman(i, bytes2Human(model->getFileSize(i)));
    }

    connect(model, &DownloadSessionModel::dataChanged, this, [this](const QModelIndex &topLeft, const QModelIndex &bottomRight) {
        if(topLeft.column() == Col_Checkbox || bottomRight.column() == Col_Checkbox) {
            QString id = ui->tabWidget->tabToolTip(ui->tabWidget->currentIndex());
            updateTotalDownloadSize(id);
        }
    });

    info.totalSizeBytes = totalDownloadSize;
    model->setSessionInfo(info);
    statusModel->setTotalSizeFields(QString::number(totalDownloadSize), bytes2Human(totalDownloadSize));
    dataModel->setTotalDownloadSize(QString::number(totalDownloadSize), bytes2Human(totalDownloadSize));

    file_tbl->setShowGrid(0);
    file_tbl->setAlternatingRowColors(1);
    file_tbl->setColumnWidth(0, 10);
    file_tbl->setColumnWidth(11, 55);
    file_tbl->setColumnWidth(14, 16);
    file_tbl->resizeColumnToContents(2);
    file_tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);

    status_tbl->resizeColumnToContents(1);
    status_tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);

    file_tbl->hideColumn(1);
    file_tbl->hideColumn(3);
    file_tbl->hideColumn(7);
    file_tbl->hideColumn(8);
    file_tbl->hideColumn(9);
    file_tbl->hideColumn(12);
    file_tbl->hideColumn(13);
    file_tbl->hideColumn(14);
    file_tbl->hideColumn(15);

    if(settingsWindow->_devMode)
    {
#ifdef QT_DEBUG
        file_tbl->showColumn(1);
        file_tbl->showColumn(3);
        file_tbl->showColumn(7);
        file_tbl->showColumn(8);
        file_tbl->showColumn(9);
        file_tbl->showColumn(12);
        file_tbl->showColumn(13);
        file_tbl->showColumn(14);
        file_tbl->showColumn(15);
#endif
    }

    chkForExisitingFiles(tabName);

    QWidget *thisWidget = ui->tabWidget->findChild<QWidget *>(tabName);
    QLabel *statusLabel = thisWidget->findChild<QLabel *>("mStatusText");

    if(files.count())
    {
        file_tbl->setEnabled(1);
        thisWidget->setEnabled(1);
        const qint64 totalBytes = model->sessionInfo().totalSizeBytes;
        statusLabel->setText(QString("0/%1 bytes (%2)").arg(totalBytes).arg(bytes2Human((double)totalBytes)));
    }
    else
    {
        statusLabel->setText(tr("Fehler! Bitte Logs konsultieren ..."));
        addLogText(tabName + tr(": Fehler beim Einlesen der SFDL Datei!"));
    }

    ui->tabWidget->setCurrentIndex(dataid);

    QSettings cfg(QSettings::IniFormat, QSettings::UserScope, "SFDLSaugerPro", "config");
    cfg.beginGroup("autodownloads");
    const bool autoDl = cfg.value("auto_downloads").toBool();

    cfg.endGroup();
    if(autoDl && file_tbl->isEnabled()) startDownloadButton();
}

void SFDLSauger::fileTableDoubleClicked(const QModelIndex &index)
{
    QString id = ui->tabWidget->tabToolTip(ui->tabWidget->currentIndex());
    DownloadSessionModel *model = m_tabModels.value(id);
    if(!model) return;

    if(index.column() == Col_Checkbox) return;

    int row = index.row();
    model->setRowChecked(row, !model->isFileChecked(row));
    updateTotalDownloadSize(id);
}

void SFDLSauger::updateTotalDownloadSize(QString id)
{
    DownloadSessionModel *model = m_tabModels.value(id);
    if(!model) return;

    qlonglong newTotalDownloadSize = 0;
    for(int i = 0; i < model->rowCount(); i++)
    {
        if(model->isFileChecked(i)) newTotalDownloadSize += model->getFileSize(i);
    }

    SessionStatusModel *statusModel = m_statusModels.value(id);
    if(statusModel) statusModel->setTotalSizeFields(QString::number(newTotalDownloadSize), bytes2Human(newTotalDownloadSize));
}

void SFDLSauger::tblItemChanged(const QModelIndex &index)
{
    Q_UNUSED(index);
    updateTotalDownloadSize(ui->tabWidget->tabToolTip(ui->tabWidget->currentIndex()));
}

void SFDLSauger::changeCHKBOX(QString id, bool lock)
{
    DownloadSessionModel *model = m_tabModels.value(id);
    if(model) model->setCheckboxesLocked(lock);
}

int SFDLSauger::addTab(QString tabText)
{
    widget = new QWidget;
    widget->setObjectName(tabText);

    QGridLayout *layout = new QGridLayout;
    QSplitter *splitter = new QSplitter(widget);
    splitter->setOrientation(Qt::Vertical);
    splitter->setChildrenCollapsible(false);

    QString setTabText = (tabText.length() > maxTabTextLength) ? (tabText.left(maxTabTextLength) + "...") : tabText;

    ui->tabWidget->setElideMode(Qt::ElideNone);
    int id = ui->tabWidget->addTab(widget, setTabText);
    ui->tabWidget->setTabToolTip(id, tabText);

    QFont releaseFont(defaultFont.defaultFamily(), 11, QFont::Bold);
    QLabel *rlsText = new QLabel();
    rlsText->setFont(releaseFont);
    rlsText->setText(tabText);
    rlsText->setProperty("role", "releaseTitle");
    layout->addWidget(rlsText);

    QToolBar *tbar = new QToolBar();
    tbar->setObjectName("toolbar");
    tbar->setFloatable(0);
    tbar->setMovable(0);
    tbar->setOrientation(Qt::Horizontal);
    tbar->setIconSize(QSize(30,30));

    QAction *btnStart = tbar->addAction(tr("Start Download"), [](bool) {});
    QToolButton *toolStart = dynamic_cast<QToolButton*>(tbar->widgetForAction(btnStart));
    toolStart->setObjectName("toolStart");
    toolStart->setIcon(QIcon(":/gfx/start.png"));
    toolStart->setCursor(Qt::PointingHandCursor);
    btnStart->setProperty("isRunning", false);
    connect(btnStart, SIGNAL(triggered(bool)), this, SLOT(startDownloadButton()));

    QAction *btnFolder = tbar->addAction(tr("Downloadpfad öffnen"), [](bool) {});
    QToolButton *toolFolder = dynamic_cast<QToolButton*>(tbar->widgetForAction(btnFolder));
    toolFolder->setIcon(QIcon(":/gfx/folder.png"));
    toolFolder->setCursor(Qt::PointingHandCursor);
    connect(btnFolder, SIGNAL(triggered(bool)), this, SLOT(openFileExplorer()));

    QAction *btnInfo = tbar->addAction(tr("SFDL Info"), [](bool) {});
    QToolButton *sfdlInfo = dynamic_cast<QToolButton*>(tbar->widgetForAction(btnInfo));
    sfdlInfo->setIcon(QIcon(":/gfx/info.png"));
    sfdlInfo->setCursor(Qt::PointingHandCursor);
    connect(btnInfo, SIGNAL(triggered(bool)), this, SLOT(openCloseSFDLTable()));

    tbar->addSeparator();

    QAction *btnFileZilla = tbar->addAction(tr("Mit FileZilla öffnen"), [](bool) {});
    QToolButton *toolFileZilla = dynamic_cast<QToolButton*>(tbar->widgetForAction(btnFileZilla));
    toolFileZilla->setIcon(QIcon(":/gfx/filezilla.png"));
    toolFileZilla->setCursor(Qt::PointingHandCursor);
    connect(btnFileZilla, SIGNAL(triggered(bool)), this, SLOT(openInFileZilla()));

    QAction *btnFtpRush = tbar->addAction(tr("Mit FTPRush V2 öffnen"), [](bool) {});
    QToolButton *toolFtpRush = dynamic_cast<QToolButton*>(tbar->widgetForAction(btnFtpRush));
    toolFtpRush->setIcon(QIcon(":/gfx/ftprush.png"));
    toolFtpRush->setCursor(Qt::PointingHandCursor);
    connect(btnFtpRush, SIGNAL(triggered(bool)), this, SLOT(openInFTPRushV2()));

    QAction *btnWinSCP = tbar->addAction(tr("Mit WinSCP öffnen"), [](bool) {});
    QToolButton *toolWinSCP = dynamic_cast<QToolButton*>(tbar->widgetForAction(btnWinSCP));
    toolWinSCP->setIcon(QIcon(":/gfx/winscp.png"));
    toolWinSCP->setCursor(Qt::PointingHandCursor);
    connect(btnWinSCP, SIGNAL(triggered(bool)), this, SLOT(openInWinSCP()));

    QAction *btnFlashFXP = tbar->addAction(tr("Mit FlashFXP öffnen"), [](bool) {});
    QToolButton *toolFlashFXP = dynamic_cast<QToolButton*>(tbar->widgetForAction(btnFlashFXP));
    toolFlashFXP->setIcon(QIcon(":/gfx/flashfxp.png"));
    toolFlashFXP->setCursor(Qt::PointingHandCursor);
    connect(btnFlashFXP, SIGNAL(triggered(bool)), this, SLOT(openInFlashFXP()));

#if defined(Q_OS_WIN)
    toolFtpRush->setEnabled(1);
    toolFlashFXP->setEnabled(1);
    toolWinSCP->setEnabled(1);
#else
    toolFtpRush->setDisabled(1);
    toolFlashFXP->setDisabled(1);
    toolWinSCP->setDisabled(1);
#endif

    if(!settingsWindow->_devMode)
    {
        toolFileZilla->setDisabled(1);
        toolFtpRush->setDisabled(1);
        toolFlashFXP->setDisabled(1);
        toolWinSCP->setDisabled(1);
    }

    tbar->addSeparator();

    QFont MAXTHREADSDownloadFont(defaultFont.defaultFamily(), 10, QFont::Bold);
    QSpinBox *MAXTHREADS = new QSpinBox();
    MAXTHREADS->setObjectName("maxdownloads");
    MAXTHREADS->setMinimum(1);
    MAXTHREADS->setSingleStep(1);
    int setMaxDownloads = settingsWindow->_max_downloads;
    if(setMaxDownloads <= 0) setMaxDownloads = 3;
    MAXTHREADS->setValue(setMaxDownloads);
    MAXTHREADS->setFixedHeight(30);
    MAXTHREADS->setFixedWidth(50);
    MAXTHREADS->setFont(MAXTHREADSDownloadFont);
    MAXTHREADS->setAlignment(Qt::AlignCenter);
    MAXTHREADS->setToolTip(tr("Maximun Download Threads"));
    connect(MAXTHREADS, QOverload<int>::of(&QSpinBox::valueChanged), [this](int value) {
        m_downloadManager->setMaxDownloads(value);
        settingsWindow->_max_downloads = value;
    });
    tbar->addWidget(MAXTHREADS);
    MAXTHREADS->setMaximum(settingsWindow->_devMode ? 10 : 3);

    QProgressBar *PROGBAR = new QProgressBar();
    PROGBAR->setObjectName("mProgBar");
    PROGBAR->setMinimum(0);
    PROGBAR->setMaximum(100);
    PROGBAR->setValue(0);
    PROGBAR->setTextVisible(1);
    PROGBAR->setFixedWidth(150);
    tbar->addWidget(PROGBAR);

    QFont totalDownloadFont(defaultFont.defaultFamily(), 10, QFont::Bold);
    QLabel *totalDownloadText = new QLabel();
    totalDownloadText->setObjectName("mStatusText");
    totalDownloadText->setFont(totalDownloadFont);
    totalDownloadText->setText(tr("Wird geladen ..."));
    totalDownloadText->setStyleSheet("height: 30px; padding: 3px;");
    totalDownloadText->setMinimumWidth(320);
    tbar->addWidget(totalDownloadText);

    tbar->show();

    QTableView *status = new QTableView();
    status->setObjectName("status");
    status->setModel(new SessionStatusModel());

    QTableView *data = new QTableView();
    data->setObjectName("data");
    data->setModel(new SessionDataModel());

    QTableView *files = new QTableView();
    files->setObjectName("files");

    layout->addWidget(tbar);
    layout->addWidget(status);
    splitter->addWidget(data);
    splitter->addWidget(files);
    layout->addWidget(splitter);
    widget->setLayout(layout);
    widget->setDisabled(1);

    return id;
}

void SFDLSauger::openCloseSFDLTable()
{
    QWidget *tabWidget = ui->tabWidget->currentWidget();
    if (!tabWidget) return;
    QTableView *data_tbl = tabWidget->findChild<QTableView *>("data");
    if (data_tbl) data_tbl->setVisible(!data_tbl->isVisible());
}

QString SFDLSauger::checkSameDownloads(QString name)
{
    int dblEntry = 0;
    for(int i = 0; i < ui->tabWidget->count(); i++)
    {
        QString id = ui->tabWidget->tabToolTip(i);
        if(id.split(QRegularExpression("\\([0-9]+\\)")).at(0) == name) dblEntry++;
    }
    return dblEntry ? (name + "(" + QString::number(dblEntry) + ")") : name;
}

QStringList SFDLSauger::dirFromFilePath(QString filePath)
{
    QRegularExpression regex("[/\\\\]");
    QStringList pathParts = filePath.split(regex);
    QString fileName = pathParts.last();
    QString cleanPath = filePath.left(filePath.length() - fileName.length());
    return QStringList() << cleanPath << fileName;
}

QString SFDLSauger::returnSubPath(QString fullPath, QString splitter)
{
    QString cleanSplitter = splitter;
    cleanSplitter.remove(QRegularExpression("\\([0-9]+\\)$"));
    cleanSplitter = cleanSplitter.normalized(QString::NormalizationForm_C);

    QString normalizedPath = fullPath.normalized(QString::NormalizationForm_C);
    normalizedPath.replace('\\', '/');
    QStringList parts = normalizedPath.split('/', Qt::SkipEmptyParts);

    int index = -1;
    for(int i = 0; i < parts.size(); ++i)
    {
        if(parts.at(i) == cleanSplitter) { index = i; break; }
    }

    if(index != -1)
    {
        QStringList subparts = parts.mid(index + 1);
        return subparts.isEmpty() ? QString() : '/' + subparts.join('/');
    }
    return parts.isEmpty() ? QString() : '/' + parts.join('/');
}

QString SFDLSauger::removeDuplicateSlashes(QString path)
{
    return path.split('/', Qt::SkipEmptyParts).join('/');
}

void SFDLSauger::startDownload(QString tabID, bool userInitiated)
{
    if(!userInitiated)
    {
        QSettings cfg(QSettings::IniFormat, QSettings::UserScope, "SFDLSaugerPro", "config");
        cfg.beginGroup("autodownloads");
        const bool autoDl = cfg.value("auto_downloads").toBool();
        cfg.endGroup();
        if(!autoDl && m_downloadManager->getTabDownloadCount(tabID) == 0) return;
    }
    if(m_downloadManager->getRunningDownloads() >= m_downloadManager->getMaxDownloads()) return;

    QString id = tabID.isEmpty() ? ui->tabWidget->tabToolTip(ui->tabWidget->currentIndex()) : tabID;
    QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(id);
    if(!widget1) return;

    DownloadSessionModel *model = m_tabModels.value(id);
    if(!model) return;

    const DownloadSessionInfo &info = model->sessionInfo();

    for(int i = 0; i < model->getRowCount(); i++)
    {
        int globalFree = m_downloadManager->getMaxDownloads() - m_downloadManager->getRunningDownloads();
        if(globalFree <= 0) break;

        QToolBar *widget4 = widget1->findChild<QToolBar *>("toolbar");
        if(!widget4) return;
        QSpinBox *widget5 = widget4->findChild<QSpinBox *>("maxdownloads");
        if(!widget5) return;

        int tabFree = widget5->value() - m_downloadManager->getTabDownloadCount(id);
        if(tabFree <= 0) break;

        int fileStatus = model->getFileStatusId(i);
        if(model->isFileChecked(i) && (fileStatus == 0 || fileStatus == 2 || fileStatus == 3 || fileStatus == 9))
        {
            if(rowHasActiveWorker(id, i))
            {
                m_downloadManager->setPendingRestart(id, true);
                continue;
            }

            QString rawFullFtpPath = model->getFileFtpPath(i).normalized(QString::NormalizationForm_C);
            QStringList ftpParts = dirFromFilePath(rawFullFtpPath);
            QString ftpDir = ftpParts.at(0);
            ftpDir.replace('\\', '/');
            QString pureFtpFileName = ftpParts.at(1);

            QString relSubFile = model->getFileDisplayName(i);
            if(settingsWindow->_flatDownloads) relSubFile = QFileInfo(relSubFile).fileName();

            QString targetFile = QDir::cleanPath(settingsWindow->_downloadPath + "/" + id + "/" + relSubFile);
            QString localSaveDir = QDir::toNativeSeparators(QFileInfo(targetFile).absolutePath());
            QString fullFilePath = QDir::toNativeSeparators(targetFile);

            QDir dir;
            if(!dir.mkpath(localSaveDir))
            {
                addLogText("<font color=\"#e53935\">Konnte Verzeichnis nicht erstellen: " + localSaveDir + "</font>");
                continue;
            }

            qint64 fileSize = model->getFileSize(i);
            int chunksToUse = 1;
            if(settingsWindow->_download_useChunks && fileSize > (100 * 1024 * 1024))
            {
                chunksToUse = qBound(1, qMin((int)(fileSize / (100 * 1024 * 1024)), qMin(globalFree, qMin(tabFree, 5))), 5);
            }

            model->setRowChunkInfo(i, chunksToUse, chunksToUse);
            const QString rowKey = id + "|" + QString::number(i);
            m_downloadManager->removeRowSession(rowKey);
            m_downloadManager->removeLastRowUpdate(rowKey);

            if(chunksToUse > 1)
            {
                model->setRowProgress(i, 0, fileSize, 0);
                QFile f(fullFilePath);
                if(f.open(QIODevice::WriteOnly)) { f.resize(fileSize); f.close(); }
            }

            qint64 currentOffset = 0;
            qint64 step = (chunksToUse > 1) ? (fileSize / chunksToUse) : fileSize;

            for(int c = 0; c < chunksToUse; ++c)
            {
                QStringList downloadList;
                downloadList << id << info.host << info.port << info.user << info.pass << ftpDir
                             << localSaveDir << pureFtpFileName << QString::number(i)
                             << settingsWindow->_ftpProxyHost << settingsWindow->_ftpProxyPort
                             << settingsWindow->_ftpProxyUser << settingsWindow->_ftpProxyPass
                             << QString::number(settingsWindow->_ftpTimeout)
                             << (settingsWindow->_ftpDebug ? QStringLiteral("1") : QStringLiteral("0"))
                             << QString::number(settingsWindow->_ftpTimeoutTransfer);

                auto thread = new QThread;
                auto worker = new FTPDownload(downloadList);

                worker->m_isChunked = (chunksToUse > 1);
                worker->m_isMasterChunk = (c == 0);
                worker->m_chunkStart = currentOffset;
                worker->m_chunkEnd = (c == chunksToUse - 1) ? fileSize : (currentOffset + step);
                worker->m_totalSize = fileSize;
                worker->m_chunkIndex = c;

                worker->moveToThread(thread);

                connect(worker, SIGNAL(doProgress(QString,int,qint64,qint64,bool,bool)), this, SLOT(updateDownloadProgress(QString,int,qint64,qint64,bool,bool)));
                connect(worker, SIGNAL(statusUpdateFile(QString,int,QString,int)), this, SLOT(updateDownloadFileStatus(QString,int,QString,int)));
                connect(worker, SIGNAL(error(QString)), this, SLOT(downloadError(QString)));
                connect(worker, SIGNAL(sendLogText(QString)), this, SLOT(addLogText(QString)));
                connect(worker, SIGNAL(doChunkProgress(QString,int,int,qint64,qint64)), this, SLOT(updateChunkedDownloadProgress(QString,int,int,qint64,qint64)));
                connect(worker, SIGNAL(chunkFinished(QString,int,int)), this, SLOT(onChunkFinished(QString,int,int)));
                connect(thread, SIGNAL(started()), worker, SLOT(process()));
                connect(worker, SIGNAL(finished()), thread, SLOT(quit()));

                connect(thread, &QThread::finished, this, [this, worker, thread, id]() {
                    m_downloadManager->unregisterWorker(worker);
                    worker->deleteLater();
                    thread->deleteLater();
                
                    if (m_downloadManager->isPendingRestart(id)) {
                        m_downloadManager->setPendingRestart(id, false);
                    }
                
                    if (m_downloadManager->isTabStopped(id) || allDownloadsDone(id)) {
                        return;
                    }
                
                    bool hasPendingFreshFiles = false;
                    if (DownloadSessionModel *model = m_tabModels.value(id)) {
                        for (int i = 0; i < model->rowCount(); ++i) {
                            if (model->isFileChecked(i) && (model->getFileStatusId(i) == 0 || model->getFileStatusId(i) == 9)) {
                                hasPendingFreshFiles = true;
                                break;
                            }
                        }
                    }

                    if (hasPendingFreshFiles) {
                        startDownload(id);
                    } else if (settingsWindow->_ftpRetry) {
                        QTimer::singleShot(3000, this, [this, id]() {
                            if (!m_downloadManager->isTabStopped(id)) {
                                startDownload(id);
                            }
                        });
                    }
                });


                thread->start();
                m_downloadManager->registerWorker(worker);
                m_downloadManager->acquireDownloadSlot(id, 1);
                updateDownloadFileStatus(id, i, tr("Wird geladen ..."), 1);
                currentOffset = worker->m_chunkEnd;
            }
            addLogText(tr("Lade: ") + relSubFile + (chunksToUse > 1 ? QString(" [%1 Chunks]").arg(chunksToUse) : ""));
        }
    }
}

void SFDLSauger::stopDownload(QString id)
{
    if(id.isEmpty()) {
        int tabIndex = ui->tabWidget->currentIndex();
        if(tabIndex < 0) return;
        id = ui->tabWidget->tabToolTip(tabIndex);
    }

    m_downloadManager->setPendingRestart(id, false);
    m_downloadManager->setTabStopped(id, true);

    if(!allDownloadsDone(id)) addLogText(id + tr(": Download abgebrochen!"));

    QSet<int> abortedRows;
    QSet<int> chunkedRows;
    QHash<QString, QSharedPointer<int>> removeCounters;
    int releasedSlots = 0;

    for(FTPDownload *w : m_downloadManager->getWorkers())
    {
        if(!w || w->_id != id) continue;
        QThread *t = w->thread();
        if(!t || !t->isRunning()) continue;

        disconnect(w, nullptr, this, nullptr);
        abortedRows.insert(w->_tableRow);
        releasedSlots++;

        if(w->m_isChunked)
        {
            chunkedRows.insert(w->_tableRow);
            QSharedPointer<int> &counter = removeCounters[w->filePath()];
            if(counter.isNull()) counter = QSharedPointer<int>::create(0);
            ++(*counter);

            const QString path = w->filePath();
            const QSharedPointer<int> cnt = counter;
            connect(t, &QThread::finished, this, [this, id, path, cnt]() {
                if(--(*cnt) > 0) return;
                if(QFile::exists(path))
                {
                    if(QFile::remove(path))
                        addLogText(id + tr(": Datei gelöscht (Chunk-Download abgebrochen): ") + QFileInfo(path).fileName());
                    else
                        addLogText(id + tr(": FEHLER: Datei konnte nicht gelöscht werden: ") + QFileInfo(path).fileName());
                }
            });
        }

        QMetaObject::invokeMethod(w, "abort", Qt::QueuedConnection);
    }

    for(int i = 0; i < releasedSlots; ++i) m_downloadManager->releaseDownloadSlot(id);

    const QString prefix = id + "|";
    m_downloadManager->clearRowSessionsByPrefix(prefix);
    m_downloadManager->clearLastRowUpdatesByPrefix(prefix);

    QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(id);
    if(!widget1) return;

    DownloadSessionModel *model = m_tabModels.value(id);
    if(!model) return;

    for(int row : std::as_const(abortedRows))
    {
        if(chunkedRows.contains(row))
        {
            model->setRowProgress(row, 0, model->getFileSize(row), 0);
            model->setRowChunkProgressList(row, QVariantList());
        }
        applyFileStatus(id, row, tr("User Abbruch!"), 9, false);
    }

    SessionStatusModel *statusModel = m_statusModels.value(id);
    if(statusModel)
    {
        statusModel->setTimeStop(QString::number(statusModel->getTimeLast().toLongLong() - statusModel->getTimeStart().toLongLong()));
        qint64 totalLoaded = model->getTotalDownloadedBytes();
        statusModel->setBytesLoadedText(QString::number(totalLoaded));
        statusModel->setBytesLoadedHuman(bytes2Human(totalLoaded));

        QProgressBar *mBar = widget1->findChild<QProgressBar *>("mProgBar");
        qlonglong totalSize = statusModel->getTotalSizeRaw().toLongLong();
        if(mBar && totalSize > 0)
            mBar->setValue(static_cast<int>(qBound(0LL, (totalLoaded * 100) / totalSize, 100LL)));
    }

    QToolBar *widget2 = widget1->findChild<QToolBar *>("toolbar");
    if(widget2) {
        QToolButton *widget3 = widget2->findChild<QToolButton *>("toolStart");
        if(widget3) widget3->setEnabled(1);
    }

    changeCHKBOX(id, false);
}

void SFDLSauger::downloadError(QString error)
{
    addLogText(tr("<font color=\"#e53935\">[") + error + tr("] Allgemeiner FTP Download Fehler!</font>"));
    MsgWarning(tr("Download Fehler"), "[" + error + tr("] Allgemeiner FTP Download Fehler!"));
}

void SFDLSauger::releaseDownloadSlot(const QString &tabID) { m_downloadManager->releaseDownloadSlot(tabID); }

bool SFDLSauger::rowHasActiveWorker(const QString &tabID, int row) const { return m_downloadManager->rowHasActiveWorker(tabID, row); }

void SFDLSauger::updateDownloadProgress(QString tabID, int nRow, qint64 read, qint64 total, bool overwriteTime, bool firstUpdate)
{
    Q_UNUSED(firstUpdate);
    QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(tabID);
    if(!widget1) return;

    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model || nRow < 0 || nRow >= model->rowCount()) return;

    if(!overwriteTime && m_downloadManager->getTabDownloadCount(tabID) <= 0) return;

    const qint64 fileSize = model->getFileSize(nRow);
    if(fileSize > 0) total = fileSize;
    if(read < 0) read = 0;
    if(total > 0 && read > total) read = total;

    const qint64 currentMSecs = QDateTime::currentMSecsSinceEpoch();
    const QString key = tabID + "|" + QString::number(nRow);

    const bool finalUpdate = (total > 0 && read >= total);
    if(!overwriteTime && !finalUpdate && (currentMSecs - m_downloadManager->getLastRowUpdate(key)) < 250) return;
    m_downloadManager->setLastRowUpdate(key, currentMSecs);

    int progress = (total > 0) ? qBound(0, static_cast<int>((read * 100) / total), 100) : 0;
    qint64 zeit_s = 0;
    qint64 mbSec = 0;

    if(!overwriteTime)
    {
        DownloadManager::RowSession sess = m_downloadManager->getRowSession(key);
        if(sess.startMs == 0 || read < sess.baseRead)
        {
            sess.startMs = currentMSecs;
            sess.baseRead = read;
        }
        qint64 diff_ms = qMax<qint64>(1, currentMSecs - sess.startMs);
        zeit_s = diff_ms / 1000;
        mbSec = ((read - sess.baseRead) * 1000) / diff_ms;

        m_downloadManager->setRowSession(key, sess);
        model->setRowTimeStart(nRow, sess.startMs);
        model->setRowTimeLast(nRow, currentMSecs);
    }

    model->setRowSpeed(nRow, bytes2Human(mbSec) + "/s");
    model->setRowTotalTime(nRow, seconds_to_DHMS(zeit_s));
    model->setRowProgress(nRow, read, total, progress);

    SessionStatusModel *statusModel = m_statusModels.value(tabID);
    if(!statusModel) return;

    qlonglong t_totalSize = statusModel->getTotalSizeRaw().toLongLong();
    qlonglong t_sizeLoaded = model->getTotalDownloadedBytes();
    if(t_totalSize > 0 && t_sizeLoaded > t_totalSize) t_sizeLoaded = t_totalSize;

    const qlonglong baseline = statusModel->getResume().toLongLong();
    qlonglong t_startTime_ms = statusModel->getTimeStart().toLongLong();
    qlonglong t_stopTime_ms = statusModel->getTimeStop().toLongLong();
    qint64 t_zeit_s = 0;
    qint64 t_mbSec = 0;

    if(!overwriteTime)
    {
        if(t_startTime_ms == 0)
        {
            statusModel->setTimeStart(QString::number(currentMSecs));
            statusModel->setTimeLast(QString::number(currentMSecs));
        }
        else
        {
            statusModel->setTimeLast(QString::number(currentMSecs));
            qint64 t_diff_ms = currentMSecs - t_startTime_ms;
            if(t_stopTime_ms > 0)
            {
                t_diff_ms += t_stopTime_ms;
                statusModel->setTimeStop(QString::number(0));
            }
            t_diff_ms = qMax<qint64>(1, t_diff_ms);
            t_zeit_s = t_diff_ms / 1000;
            t_mbSec = (qMax<qlonglong>(0, t_sizeLoaded - baseline) * 1000) / t_diff_ms;
        }
    }

    statusModel->setBytesLoaded(QString::number(t_sizeLoaded));
    statusModel->setBytesLoadedHuman(bytes2Human(t_sizeLoaded));
    statusModel->setSpeed(bytes2Human(t_mbSec) + "/s");
    statusModel->setTotalTime(seconds_to_DHMS(t_zeit_s));

    if(t_totalSize > 0)
    {
        int totalProgress = static_cast<int>(qBound(0LL, (t_sizeLoaded * 100) / t_totalSize, 100LL));
        QProgressBar *mBar = widget1->findChild<QProgressBar *>("mProgBar");
        if(mBar) mBar->setValue(totalProgress);

        int targetTabIndex = ui->tabWidget->indexOf(widget1);
        if(targetTabIndex != -1 && targetTabIndex == ui->tabWidget->currentIndex())
        {
            if(totalProgress > 0 && totalProgress < 100) m_taskbarProgress->setProgress(totalProgress);
            else m_taskbarProgress->clearProgress();
        }
    }

    QLabel *statusLabel = widget1->findChild<QLabel *>("mStatusText");
    if(statusLabel)
    {
        QString remainingStr;
        if(t_totalSize > 0 && t_sizeLoaded < t_totalSize && t_mbSec > 0)
            remainingStr = tr(" | Rest: ") + seconds_to_DHMS((t_totalSize - t_sizeLoaded) / t_mbSec);
        statusLabel->setText(bytes2Human(t_sizeLoaded) + tr(" von ") + bytes2Human(t_totalSize) + tr(" geladen. (") + bytes2Human(t_mbSec) + "/s | " + seconds_to_DHMS(t_zeit_s) + remainingStr + ")");
    }
}

void SFDLSauger::updateChunkedDownloadProgress(QString tabID, int nRow, int chunkIndex, qint64 chunkRead, qint64 totalSize)
{
    if(m_downloadManager->getTabDownloadCount(tabID) <= 0) return;

    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model || nRow < 0 || nRow >= model->rowCount()) return;

    const int totalChunks = qMax(1, model->getRowTotalChunks(nRow));
    QVariantList chunkList = model->getRowChunkProgressList(nRow);
    while(chunkList.size() < totalChunks) chunkList.append(qint64(0));

    if(chunkIndex < 0 || chunkIndex >= chunkList.size()) return;

    const qint64 baseSize = totalSize / totalChunks;
    const qint64 maxForChunk = (chunkIndex == totalChunks - 1) ? (totalSize - baseSize * (totalChunks - 1)) : baseSize;

    chunkList[chunkIndex] = qMax<qint64>(chunkList[chunkIndex].toLongLong(), qMin(chunkRead, maxForChunk));
    model->setRowChunkProgressList(nRow, chunkList);

    qint64 totalReadForFile = 0;
    for(const QVariant &val : std::as_const(chunkList)) totalReadForFile += val.toLongLong();

    updateDownloadProgress(tabID, nRow, totalReadForFile, totalSize, false, false);
}

void SFDLSauger::onChunkFinished(QString tabID, int nRow, int chunkIndex)
{
    Q_UNUSED(chunkIndex);
    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model || nRow < 0 || nRow >= model->rowCount()) { startDownload(tabID); return; }

    const int cur = model->getFileStatusId(nRow);
    if(cur == 2 || cur == 3 || cur == 9 || cur == 10) { startDownload(tabID); return; }

    int remaining = qMax(0, model->getRowRemainingChunks(nRow) - 1);
    model->setRowChunkInfo(nRow, remaining, model->getRowTotalChunks(nRow));

    if(remaining > 0) { startDownload(tabID); return; }

    const qint64 fileSize = model->getFileSize(nRow);
    qint64 sum = 0;
    const QVariantList chunkList = model->getRowChunkProgressList(nRow);
    for(const QVariant &v : chunkList) sum += v.toLongLong();

    if(fileSize > 0 && sum >= fileSize)
    {
        model->setRowChunkProgressList(nRow, QVariantList());
        applyFileStatus(tabID, nRow, tr("Fertig!"), 10, false);
    }
    else applyFileStatus(tabID, nRow, tr("Chunk-Download unvollständig"), 2, false);
}

void SFDLSauger::updateDownloadFileStatus(QString tabID, int nRow, QString statusMsg, int status)
{
    applyFileStatus(tabID, nRow, statusMsg, status, true);
}

void SFDLSauger::applyFileStatus(QString tabID, int nRow, QString statusMsg, int status, bool releaseSlot)
{
    QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(tabID);
    SessionStatusModel *statusModel = m_statusModels.value(tabID);

    const bool endState = (status == 9 || status == 10 || status == 2 || status == 3);
    if(releaseSlot && endState) releaseDownloadSlot(tabID);

    DownloadSessionModel *model = m_tabModels.value(tabID);
    if(!model || nRow < 0 || nRow >= model->rowCount()) return;

    if(status == 10 || status == 9) model->setRowChunkInfo(nRow, 0, 0);
    model->setRowStatus(nRow, statusMsg, status);

    if(status == 9 && statusModel) statusModel->setStatus(statusMsg, QString::number(status));

    if(status == 10)
    {
        qint64 fileSize = model->getFileSize(nRow);
        model->setRowProgress(nRow, fileSize, fileSize, 100);
        addLogText(model->getFileDisplayName(nRow) + tr(": Fertig!"));

        if(allDownloadsDone(tabID))
        {
            disableStartStopButton(tabID);
            if(widget1)
            {
                QProgressBar *mBar = widget1->findChild<QProgressBar *>("mProgBar");
                if(mBar) mBar->setValue(100);
            }

            if(settingsWindow->_sfdl_move_file_to_download && statusModel)
            {
                QString sfdl_src = QDir::cleanPath(statusModel->getSfdlFullPath());
                QString dest_path = QDir::cleanPath(settingsWindow->_downloadPath + "/" + tabID + "/");
                QString dest_filepath = QDir::toNativeSeparators(QDir(dest_path).filePath(QFileInfo(sfdl_src).fileName()));

                if(QFile::rename(sfdl_src, dest_filepath))
                    addLogText(tabID + tr(": SFDL Datei in den Download-Pfad verschoben."));
                else
                    addLogText(tabID + tr(": FEHLER: Konnte SFDL Datei nicht in den Download-Pfad verschieben!"));
            }

            runNextStep(tabID);
            return;
        }
        startDownload(tabID);
    }
}

bool SFDLSauger::allDownloadsDone(QString id)
{
    DownloadSessionModel *model = m_tabModels.value(id);
    if(!model) return false;
    bool done = model->allFilesComplete();
    if(done) m_taskbarProgress->clearProgress();
    return done;
}

void SFDLSauger::sendNotifications(QString id)
{
    if(settingsWindow->_send_notifications)
    {
        QString n_title = "SFDLSauger Pro";
        QString n_text = id + tr(" - Download beendet!");
        if(settingsWindow->_send_pushover) m_notifier->sendMessage(NotificationClient::Pushover, n_title, n_text);
        if(settingsWindow->_send_pushsafer) m_notifier->sendMessage(NotificationClient::Pushsafer, n_title, n_text);
        if(settingsWindow->_send_email) m_notifier->sendMessage(NotificationClient::Email, n_title, n_text);
    }
    runNextStep(id);
}

void SFDLSauger::startSystemCommands(QString id)
{
    m_systemCommandManager->startCommands(id, settingsWindow->_downloadPath, settingsWindow->getCustomCommands());
    runNextStep(id);
}

void SFDLSauger::chkAllTabDownloadsAreDone()
{
    bool allDone = false;
    for(int i = 0; i < ui->tabWidget->count(); ++i)
    {
        QString tabID = ui->tabWidget->tabToolTip(i);
        if(!tabID.isEmpty()) allDone = allDownloadsDone(tabID);
    }
    if(allDone && settingsWindow->_shutdown_pc) shutdownPC();
}

void SFDLSauger::createSpeedreport(QString id)
{
    if(!settingsWindow->_speedreport_create) { runNextStep(id); return; }

    DownloadSessionModel *model = m_tabModels.value(id);
    if(!model) { runNextStep(id); return; }

    int totalFileCount = 0;
    QStringList fileList;
    for(int i = 0; i < model->rowCount(); i++)
    {
        if(model->isFileChecked(i) && model->getFileStatusId(i) == 10)
        {
            totalFileCount++;
            fileList.append(model->getFileDisplayName(i) + " [" + bytes2Human(model->getFileSize(i)) + "]");
        }
    }

    SessionDataModel *dataModel = m_dataModels.value(id);
    SessionStatusModel *statusModel = m_statusModels.value(id);

    QString mbSec = statusModel ? statusModel->getSpeed() : QString();
    if(mbSec.startsWith('0')) mbSec.remove(0, 1);

    SpeedReportData data;
    data.tabId = id;
    data.uploader = dataModel ? dataModel->getValueByIndex(2) : QString();
    data.totalFileCount = totalFileCount;
    data.sizeLoaded = statusModel ? statusModel->getBytesLoadedHuman() : QString();
    data.mbSec = mbSec;
    data.zeit = statusModel ? statusModel->getTotalTime() : QString();
    data.fileList = fileList;

    QString reportPath = QDir::cleanPath(settingsWindow->_downloadPath + "/" + id) + "/";
    m_speedReportGenerator->generate(data, reportPath, settingsWindow->_speedreport_create,
                                     settingsWindow->_speedreport_list_files, settingsWindow->_speedreport_auto_open);
    runNextStep(id);
}

void SFDLSauger::crc32Check(QString id)
{
    if(id.isEmpty()) id = ui->tabWidget->tabToolTip(ui->tabWidget->currentIndex());

    DownloadSessionModel *model = m_tabModels.value(id);
    if(!model) return;

    QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(id);
    QTableView *file_tbl = widget1 ? widget1->findChild<QTableView *>("files") : nullptr;

    QString path = settingsWindow->_downloadPath + "/" + id + "/";
    if(file_tbl) file_tbl->showColumn(Col_Crc32);

    QList<CrcTask> tasks;
    for(int i = 0; i < model->rowCount(); i++)
    {
        if(model->isFileChecked(i) && model->getFileStatusId(i) == 10 && model->getFileCrc32(i).isEmpty())
        {
            QString relFile = model->getFileDisplayName(i);
            if(settingsWindow->_flatDownloads) relFile = QFileInfo(relFile).fileName();

            CrcTask task;
            task.id = id;
            task.row = i;
            task.filePath = QDir::cleanPath(path + "/" + relFile);
            tasks.append(task);
        }
    }

    if(!tasks.isEmpty()) m_crcSfvManager->startCrcCheck(tasks);
}

void SFDLSauger::onCrcAllTasksDone(const QString &tabId) { runNextStep(tabId); }

void SFDLSauger::updateCRC32(QString id, int nRow, QString crc32Data)
{
    DownloadSessionModel *model = m_tabModels.value(id);
    if(model) model->setRowCrc32(nRow, crc32Data);
}

void SFDLSauger::sfvCheck(QString id)
{
    DownloadSessionModel *model = m_tabModels.value(id);
    if(!model) return;

    QString basePath = QDir::toNativeSeparators(QDir::cleanPath(settingsWindow->_downloadPath + "/" + id + "/"));
    QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(id);
    QTableView *file_tbl = widget1 ? widget1->findChild<QTableView *>("files") : nullptr;

    for(int j = 0; j < model->rowCount(); j++)
    {
        if(model->getFileCrc32(j).isEmpty())
        {
            QTimer::singleShot(1000, this, [this, id]() { sfvCheck(id); });
            return;
        }
    }

    QRegularExpression re("^([^;].+) ([0-9a-zA-Z]{8})$");
    if(file_tbl) file_tbl->showColumn(Col_Sfv);

    QHash<QString, QMap<QString, QString>> sfvCache;

    for(int k = 0; k < model->rowCount(); k++)
    {
        QString relativeFilePath = model->getFileDisplayName(k).trimmed();
        if(relativeFilePath.isEmpty()) continue;
        if(settingsWindow->_flatDownloads) relativeFilePath = QFileInfo(relativeFilePath).fileName();

        QFileInfo fileInfo(QDir::toNativeSeparators(QDir::cleanPath(basePath + "/" + relativeFilePath)));
        QString absoluteDir = fileInfo.absolutePath() + "/";
        QString pureFileName = fileInfo.fileName();

        QDir dir(absoluteDir);
        QStringList sfvList = dir.entryList(QStringList() << "*.sfv", QDir::Files);
        if(sfvList.isEmpty()) continue;

        QString sfvFilePath = absoluteDir + sfvList.first();
        if(!sfvCache.contains(sfvFilePath))
        {
            QMap<QString, QString> currentSfvData;
            QFile inputFile(sfvFilePath);
            if(inputFile.open(QIODevice::ReadOnly | QIODevice::Text))
            {
                QTextStream in(&inputFile);
                while(!in.atEnd())
                {
                    QString line = in.readLine().trimmed();
                    if(line.isEmpty() || line.startsWith(";")) continue;

                    QRegularExpressionMatch match = re.match(line);
                    if(match.hasMatch())
                        currentSfvData.insert(match.captured(1).trimmed().toLower(), match.captured(2).toUpper().trimmed());
                }
                inputFile.close();
            }
            sfvCache.insert(sfvFilePath, currentSfvData);
        }

        QMap<QString, QString> sfvData = sfvCache.value(sfvFilePath);
        if(sfvData.contains(pureFileName.toLower()))
        {
            QString expectedSfvCrc = sfvData.value(pureFileName.toLower());
            QString calculatedCrc = model->getFileCrc32(k).toUpper().trimmed();
            model->setRowSfv(k, calculatedCrc == expectedSfvCrc ? "OK" : "FAIL");
        }
    }

    addLogText(tr("[") + id + tr("] SFV-Prüfung abgeschlossen!"));
    runNextStep(id);
}

void SFDLSauger::chkForExisitingFiles(QString id)
{
    if(id.isEmpty()) id = ui->tabWidget->tabToolTip(ui->tabWidget->currentIndex());

    DownloadSessionModel *model = m_tabModels.value(id);
    if(!model) return;

    QDir pathCHK(settingsWindow->_downloadPath + "/" + id);
    if(!pathCHK.exists()) return;

    qint64 totalResume = 0;

    for(int i = 0; i < model->rowCount(); i++)
    {
        QString fileName = model->getFileDisplayName(i);
        if(settingsWindow->_flatDownloads) fileName = QFileInfo(fileName).fileName();

        QFileInfo chkFile(QDir::cleanPath(settingsWindow->_downloadPath + "/" + id + "/" + fileName));
        if(chkFile.exists() && chkFile.isFile())
        {
            qint64 currentFileSize = chkFile.size();
            qint64 totalFileSize = model->getFileSize(i);
            totalResume += currentFileSize;

            if(currentFileSize >= totalFileSize)
            {
                applyFileStatus(id, i, tr("Fertig!"), 10, false);
                updateDownloadProgress(id, i, totalFileSize, totalFileSize, true, true);
            }
            else
            {
                applyFileStatus(id, i, tr("User Abbruch!"), 9, false);
                model->setRowResume(i, currentFileSize);
                updateDownloadProgress(id, i, currentFileSize, totalFileSize, true, true);
            }
        }
    }

    SessionStatusModel *statusModel = m_statusModels.value(id);
    if(statusModel) statusModel->setResume(QString::number(totalResume));
    if(allDownloadsDone(id)) disableStartStopButton(id);
}

void SFDLSauger::unrarDeleteFiles(QString id)
{
    if(!settingsWindow->_unrarAutoDelete) { runNextStep(id); return; }

    QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(id);
    DownloadSessionModel *model = m_tabModels.value(id);
    if(!widget1 || !model) { runNextStep(id); return; }

    QLabel *statusLabel = widget1->findChild<QLabel *>("mStatusText");
    QStringList filePaths;
    for(int i = 0; i < model->rowCount(); i++)
    {
        if(model->isFileChecked(i))
        {
            QString relFile = model->getFileDisplayName(i);
            if(settingsWindow->_flatDownloads) relFile = QFileInfo(relFile).fileName();
            filePaths.append(relFile);
        }
    }

    connect(m_fileCleanupManager, &FileCleanupManager::statusChanged, this, [statusLabel](const QString& status) {
        if (statusLabel) statusLabel->setText(status);
    }, Qt::SingleShotConnection);

    connect(m_fileCleanupManager, &FileCleanupManager::cleanupFinished, this, [this, id, statusLabel](int removedCount, const QStringList& failedFiles) {
        for(const QString& failedFile : failedFiles)
            addLogText(tr("<font color=\"#e53935\">Fehler beim Löschen von: %1</font>").arg(failedFile));

        if(removedCount > 0)
        {
            if (statusLabel) statusLabel->setText(QString::number(removedCount) + tr(" RAR Dateien entfernt!"));
            addLogText(QString::number(removedCount) + tr(" RAR Dateien entfernt!"));
        }
        else if (statusLabel) statusLabel->setText(tr("Keine RAR Dateien gelöscht."));

        runNextStep(id);
    }, Qt::SingleShotConnection);

    m_fileCleanupManager->deleteRarFiles(id, filePaths, settingsWindow->_downloadPath, settingsWindow->_unrarAutoDelete);
}

void SFDLSauger::unrarFiles(QString id)
{
    DownloadSessionModel *model = m_tabModels.value(id);
    if(!model) return;

    QList<UnrarJob> jobs;
    QString basePath = QDir::toNativeSeparators(QDir::cleanPath(settingsWindow->_downloadPath + "/" + id + "/"));
    QRegularExpression rarMatch("(part[1].rar|[^part2-99999].rar|.+.rar)$", QRegularExpression::CaseInsensitiveOption);

    for(int i = 0; i < model->rowCount(); i++)
    {
        QString rawPath = model->getFileDisplayName(i);
        if(settingsWindow->_flatDownloads) rawPath = QFileInfo(rawPath).fileName();
        QString fileName = QFileInfo(rawPath).fileName();

        if(rarMatch.match(fileName).hasMatch())
        {
            QString fullFilePath = QDir::toNativeSeparators(QDir::cleanPath(basePath + "/" + rawPath));
            QFileInfo fCHK(fullFilePath);
            if (fCHK.exists() && fCHK.isFile())
            {
                UnrarJob job;
                job.id = id;
                job.filePath = fullFilePath;
                job.extractPath = QDir::toNativeSeparators(fCHK.absolutePath() + "/");
                jobs.append(job);
            }
        }
    }

    if(jobs.isEmpty())
    {
        addLogText(tr("<font color=\"#e53935\">[") + id + tr("] UnRAR: Keine RAR Datei(en) zum auspacken gefunden!</font>"));
        m_processStepManager->setStep(id, ProcessStep::SysCommands);
        runNextStep(id);
        return;
    }

    bool useInternal = settingsWindow->_unrar_user_internal;
    QString unrarPath = settingsWindow->_unrarPath;

    if(!useInternal && !unrarPath.isEmpty() && !QFileInfo::exists(unrarPath))
    {
        addLogText(tr("<font color=\"#e53935\">Externes UnRAR in [%1] konnte nicht gefunden werden!</font>").arg(unrarPath));
        m_processStepManager->setStep(id, ProcessStep::SysCommands);
        runNextStep(id);
        return;
    }

    if(!useInternal && unrarPath.isEmpty())
    {
        m_processStepManager->setStep(id, ProcessStep::SysCommands);
        runNextStep(id);
        return;
    }

    m_unrarManager->startUnrar(jobs, useInternal, unrarPath);
}

void SFDLSauger::unrarProgressUpdate(QString id, QString fileName, int progress)
{
    QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(id);
    if(!widget1) return;
    QProgressBar *mProgBar = widget1->findChild<QProgressBar *>("mProgBar");
    if(mProgBar) mProgBar->setValue(progress);
    addLogText(id + tr(": UnRAR Datei: ") + fileName + " - " + QString::number(progress) + "%");
}

void SFDLSauger::on_tabWidget_tabCloseRequested(int index)
{
    QString id = ui->tabWidget->tabToolTip(index);
    QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(id);
    if(!widget1) return;

    QLabel *statusLabel = widget1->findChild<QLabel *>("mStatusText");
    if(widget1->isEnabled() == false && statusLabel && statusLabel->text() != tr("Fehler! Bitte Logs konsultieren ..."))
    {
        addLogText("<font color=\"#e53935\">" + widget1->objectName() + tr(": Einlesen der Daten nicht abgeschlossen! Entfernen erst nach Abschluß möglich.</font>"));
        return;
    }

    QMessageBox::StandardButton reply = QMessageBox::question(this, id, tr("Download wirklich entfernen?"), QMessageBox::Yes | QMessageBox::No);
    if(reply == QMessageBox::Yes)
    {
        stopDownload(id);
        m_crcSfvManager->stopAll(id);
        m_unrarManager->stopAll(id);

        if (auto *m = m_tabModels.take(id)) m->deleteLater();
        if (auto *sm = m_statusModels.take(id)) sm->deleteLater();
        if (auto *dm = m_dataModels.take(id)) dm->deleteLater();

        for(int i = g_SFVTimer.size() - 1; i >= 0; --i)
        {
            QTimer* t = g_SFVTimer.at(i);
            if(t && id == t->objectName())
            {
                t->stop();
                g_SFVTimer.removeAt(i);
                t->deleteLater();
            }
        }

        widget1->deleteLater();
        ui->tabWidget->removeTab(index);
    }
}

void SFDLSauger::on_action_ffnen_triggered()
{
    QString useDirPath = !settingsWindow->_lastSFDLpath.isEmpty() ? settingsWindow->_lastSFDLpath : qApp->applicationDirPath();
    QFileDialog dialog(this);
    dialog.setDirectory(useDirPath);
    dialog.setFileMode(QFileDialog::ExistingFiles);
    dialog.setNameFilter(tr("SFDL (*.sfdl)"));

    QStringList fileNames;
    if(dialog.exec()) fileNames = dialog.selectedFiles();

    if(fileNames.count())
    {
        settingsWindow->_lastSFDLpath = QFileInfo(fileNames.first()).absolutePath();
        foreach (QString file, fileNames) loadSFDL(file);
    }
}

void SFDLSauger::on_actionBeenden_triggered() { quitApp(); }

void SFDLSauger::on_actionLogs_anzeigen_triggered() { ui->textEdit->setHidden(!ui->textEdit->isHidden()); }

void SFDLSauger::openInFileZilla()
{
    QString id = ui->tabWidget->tabToolTip(ui->tabWidget->currentIndex());
    if (!ui->tabWidget->findChild<QWidget *>(id)) return;
    SessionDataModel *dm = m_dataModels.value(id);
    if (!dm) return;

    QString t_host = dm->getValueByIndex(7);
    if(t_host.isEmpty()) { QMessageBox::warning(this, "FileZilla", tr("Kann FileZilla nicht öffnen. Kein Server ausgwählt!")); return; }

    if(settingsWindow->_ex_path_filezilla.isEmpty())
    {
        QString ftpClientPath = QFileDialog::getOpenFileName(this, "FileZilla", "", "FileZilla (filezilla.exe)");
        if(!ftpClientPath.isEmpty()) settingsWindow->_ex_path_filezilla = ftpClientPath;
    }
    m_ftpClientLauncher->launchFileZilla(settingsWindow->_ex_path_filezilla, t_host, dm->getValueByIndex(8), dm->getValueByIndex(9), dm->getValueByIndex(10), dm->getValueByIndex(17));
}

void SFDLSauger::openInWinSCP()
{
    QString id = ui->tabWidget->tabToolTip(ui->tabWidget->currentIndex());
    if (!ui->tabWidget->findChild<QWidget *>(id)) return;
    SessionDataModel *dm = m_dataModels.value(id);
    if (!dm) return;

    QString t_host = dm->getValueByIndex(7);
    if(t_host.isEmpty()) { QMessageBox::warning(this, "WinSCP", tr("Kann WinSCP nicht öffnen. Kein Server ausgwählt!")); return; }

    if(settingsWindow->_ex_path_winscp.isEmpty())
    {
        QString ftpClientPath = QFileDialog::getOpenFileName(this, "WinSCP", "", "WinSCP (WinSCP.exe)");
        if(!ftpClientPath.isEmpty()) settingsWindow->_ex_path_winscp = ftpClientPath;
    }
    m_ftpClientLauncher->launchWinSCP(settingsWindow->_ex_path_winscp, t_host, dm->getValueByIndex(8), dm->getValueByIndex(9), dm->getValueByIndex(10), dm->getValueByIndex(17));
}

void SFDLSauger::openInFTPRushV2()
{
    QString id = ui->tabWidget->tabToolTip(ui->tabWidget->currentIndex());
    if (!ui->tabWidget->findChild<QWidget *>(id)) return;
    SessionDataModel *dm = m_dataModels.value(id);
    if (!dm) return;

    QString t_host = dm->getValueByIndex(7);
    if(t_host.isEmpty()) { QMessageBox::warning(this, "FTPRush v2", tr("Kann FTPRush v2 nicht öffnen. Kein Server ausgwählt!")); return; }

    if(settingsWindow->_ex_path_ftprush_v2.isEmpty())
    {
        QString ftpClientPath = QFileDialog::getOpenFileName(this, "FTPRush V2", "", "FTPRush (ftprush.exe)");
        if(!ftpClientPath.isEmpty()) settingsWindow->_ex_path_ftprush_v2 = ftpClientPath;
    }
    m_ftpClientLauncher->launchFTPRushV2(settingsWindow->_ex_path_ftprush_v2, t_host, dm->getValueByIndex(8), dm->getValueByIndex(9), dm->getValueByIndex(10), dm->getValueByIndex(17));
}

void SFDLSauger::openInFlashFXP()
{
    QString id = ui->tabWidget->tabToolTip(ui->tabWidget->currentIndex());
    if (!ui->tabWidget->findChild<QWidget *>(id)) return;
    SessionDataModel *dm = m_dataModels.value(id);
    if (!dm) return;

    QString t_host = dm->getValueByIndex(7);
    if(t_host.isEmpty()) { QMessageBox::warning(this, "FlashFXP", tr("Kann FlashFXP nicht öffnen. Kein Server ausgwählt!")); return; }

    if(settingsWindow->_ex_path_flashfxp.isEmpty())
    {
        QString ftpClientPath = QFileDialog::getOpenFileName(this, "FlashFXP", "", "FlashFXP (FlashFXP.exe)");
        if(!ftpClientPath.isEmpty()) settingsWindow->_ex_path_flashfxp = ftpClientPath;
    }
    m_ftpClientLauncher->launchFlashFXP(settingsWindow->_ex_path_flashfxp, t_host, dm->getValueByIndex(8), dm->getValueByIndex(9), dm->getValueByIndex(10), dm->getValueByIndex(17));
}

void SFDLSauger::on_action_ber_triggered()
{
    infoWindow->setWindowTitle(tr("Über ") + QString(APP_PRODUCT));
    infoWindow->setWindowFlags(infoWindow->windowFlags() & ~Qt::WindowContextHelpButtonHint | Qt::MSWindowsFixedSizeDialogHint);
    infoWindow->setSizeGripEnabled(false);
    if(!infoWindow->_mediaPlayer) infoWindow->playMedia();
    infoWindow->show();
}

void SFDLSauger::on_actionEinstellungen_triggered()
{
    settingsWindow->setWindowTitle(tr("Einstellungen"));
    settingsWindow->setWindowIcon(QIcon(":/gfx/gear.png"));
    settingsWindow->setWindowFlags(settingsWindow->windowFlags() & ~Qt::WindowContextHelpButtonHint);
    settingsWindow->setSizeGripEnabled(false);
    settingsWindow->setFixedSize(QSize(800, 500));
    settingsWindow->show();
}

bool SFDLSauger::eventFilter(QObject *obj, QEvent *event)
{
    if(obj == ui->textEdit || obj == ui->textEdit->viewport())
    {
        if(event->type() == QEvent::MouseMove)
        {
            QMouseEvent *me = static_cast<QMouseEvent*>(event);
            ui->textEdit->viewport()->setCursor(!ui->textEdit->anchorAt(me->pos()).isEmpty() ? Qt::PointingHandCursor : Qt::ArrowCursor);
        }
        else if(event->type() == QEvent::MouseButtonDblClick)
        {
            if(static_cast<QMouseEvent*>(event)->button() == Qt::LeftButton)
            {
                QTimer::singleShot(0, this, &SFDLSauger::openLogsDialog);
                return true;
            }
        }
        else if(event->type() == QEvent::MouseButtonRelease)
        {
            QString link = ui->textEdit->anchorAt(static_cast<QMouseEvent*>(event)->pos());
            if(!link.isEmpty()) { QDesktopServices::openUrl(QUrl(link)); return true; }
        }
    }
    return QMainWindow::eventFilter(obj, event);
}

void SFDLSauger::changeEvent(QEvent *event)
{
    if(event->type() == QEvent::LanguageChange) ui->retranslateUi(this);
    QWidget::changeEvent(event);
}

void SFDLSauger::showLogMenu(const QPoint &pos)
{
    if(logsWindow && logsWindow->isVisible()) return;
    QMenu menu(this);
    auto *action = menu.addAction(QIcon(":/gfx/log.png"), tr("Logs öffnen"));
    connect(action, &QAction::triggered, this, &SFDLSauger::openLogsDialog);
    menu.exec(ui->textEdit->mapToGlobal(pos));
}

void SFDLSauger::openLogsDialog()
{
    if(logsWindow && logsWindow->isVisible()) { logsWindow->raise(); logsWindow->activateWindow(); return; }
    if(!logsWindow) logsWindow = new LiveLogs(this);

    logsWindow->setWindowTitle("Logs");
    logsWindow->setObjectName("LogsWindow");
    logsWindow->setWindowFlags(logsWindow->windowFlags() & ~Qt::WindowContextHelpButtonHint | Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint);
    logsWindow->setSizeGripEnabled(true);
    logsWindow->show();
}

void SFDLSauger::openIRCDialog()
{
    if(ircChatWindow && ircChatWindow->isVisible()) { ircChatWindow->raise(); ircChatWindow->activateWindow(); return; }
    if(!ircChatWindow) ircChatWindow = new chatIRC(this);

    ircChatWindow->setWindowTitle("IRC Chat (" + QString(APP_PRODUCT) + " v" + QString(APP_VERSION) + ")");
    ircChatWindow->setObjectName("IrcChat");
    ircChatWindow->setWindowFlags(ircChatWindow->windowFlags() & ~Qt::WindowContextHelpButtonHint | Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint | Qt::WindowCloseButtonHint);
    ircChatWindow->setSizeGripEnabled(true);
    ircChatWindow->show();
}

void SFDLSauger::on_actionIRC_Chat_triggered() { openIRCDialog(); }

void SFDLSauger::on_actionStrukturreformator_triggered()
{
    QString home = QStandardPaths::locate(QStandardPaths::DownloadLocation, QString(), QStandardPaths::LocateDirectory);
    if(QWidget *activeWidget = ui->tabWidget->currentWidget())
    {
        QString currentDir = settingsWindow->_downloadPath + "/" + activeWidget->objectName();
        if(QDir(currentDir).exists()) home = currentDir;
    }

    QString reformatorPath = QFileDialog::getExistingDirectory(this, tr("Welcher Pfad soll restrukturiert werden?"), home, QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
    if(!reformatorPath.isEmpty())
    {
        QString release = QDir(reformatorPath).dirName();
        addLogText(tr(": Starte Strukturreformator: Release: ") + release + tr(", Pfad: ") + reformatorPath);
        FileOrganizer organizer(reformatorPath, release);
        if(organizer.reorganizeFiles()) addLogText(tr(": Alles erfolgreich neu sortiert!"));
        else addLogText("<font color=\"#e53935\">" + tr(": Fehler beim Neuordnen der Dateien!</font>"));
    }
}

void SFDLSauger::startWebServer()
{
    if(m_webServerManager->isRunning()) return;

    QStringList lines = ui->textEdit->toPlainText().split('\n', Qt::SkipEmptyParts);
    QRegularExpression re("^\\[\\d{2}-\\d{2}-\\d{4} \\d{2}:\\d{2}:\\d{2}\\]");
    QString logArchiveHtml;
    for(const QString &rawLine : std::as_const(lines))
    {
        QString trimmedLine = rawLine.trimmed();
        if(trimmedLine.isEmpty()) continue;

        QRegularExpressionMatch match = re.match(trimmedLine);
        if(match.hasMatch())
            logArchiveHtml += "<font color=\"grey\">" + match.captured(0) + "</font>" + trimmedLine.mid(match.captured(0).length()) + "<br />";
        else
            logArchiveHtml += trimmedLine + "<br />";
    }

    m_webServerManager->setApi(m_api);
    m_webServerManager->start(logArchiveHtml);
}

void SFDLSauger::stopWebServer()
{
    if(m_webServerManager->isRunning()) m_webServerManager->stop();
    else startWebServer();
}

void SFDLSauger::handleIncomingSFDL(QString xmlContent, QString fileName)
{
    QString path = settingsWindow->_webserver_upload_path;
    QDir().mkpath(path);
    fileName = QDir::toNativeSeparators(QDir::cleanPath(path + "/" + fileName));

    QFile file(fileName);
    if(file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        QTextStream out(&file);
        out.setEncoding(QStringConverter::Utf8);
        out << xmlContent;
        file.close();
        addLogText(tr("Webserver: SFDL Datei erfolgreich gespeichert: ") + fileName);
    }
    else addLogText(tr("Webserver Fehler: Konnte Datei nicht schreiben: ") + file.errorString());
}

void SFDLSauger::startFileWatching()
{
    if (!m_fileWatcherManager->isRunning())
        m_fileWatcherManager->start(settingsWindow->_filewatcher_path, ".sfdl", settingsWindow->_filewatcher_interval.toInt() * 1000);
}

void SFDLSauger::stopFileWatching() { m_fileWatcherManager->stop(); }

void SFDLSauger::updateFileWatching(const QString &newPath, int newInterval)
{
    m_fileWatcherManager->updatePath(newPath);
    m_fileWatcherManager->setInterval(newInterval * 1000);
}

void SFDLSauger::shutdownPC()
{
    QString program;
    QStringList arguments;
#if defined(Q_OS_WIN)
    program = "shutdown"; arguments << "/s" << "/t" << "0";
#elif defined(Q_OS_LINUX)
    program = "systemctl"; arguments << "poweroff";
#elif defined(Q_OS_MAC)
    program = "osascript"; arguments << "-e" << "tell app \"System Events\" to shut down";
#endif
    if(!QProcess::startDetached(program, arguments))
        addLogText(tr("Fehler: Shutdown-Befehl konnte nicht gestartet werden."));
}

void SFDLSauger::runNextStep(const QString& tabID)
{
    if(!m_processStepManager->hasWorkflow(tabID)) m_processStepManager->createWorkflow(tabID);
    if(m_processStepManager->isStopped(tabID)) { m_processStepManager->setStep(tabID, ProcessStep::Idle); m_processStepManager->removeWorkflow(tabID); return; }
    if(m_processStepManager->isPaused(tabID)) return;

    switch(m_processStepManager->getStep(tabID))
    {
    case ProcessStep::Idle:
        if(settingsWindow->_play_sound_finish) finishSound->play();
        m_processStepManager->setStep(tabID, ProcessStep::SpeedReport);
        runNextStep(tabID);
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
        m_processStepManager->setStep(tabID, settingsWindow->_crc32Check ? ProcessStep::SfvCheck : ProcessStep::Unrar);
        if(settingsWindow->_crc32Check) crc32Check(tabID); else runNextStep(tabID);
        break;
    case ProcessStep::SfvCheck:
        m_processStepManager->setStep(tabID, ProcessStep::Unrar);
        if(settingsWindow->_crc32Check && settingsWindow->_sfvCheck) sfvCheck(tabID); else runNextStep(tabID);
        break;
    case ProcessStep::Unrar:
        m_processStepManager->setStep(tabID, settingsWindow->_unrarAutoEtract ? ProcessStep::UnrarAutoDeleteFiles : ProcessStep::SysCommands);
        if(settingsWindow->_unrarAutoEtract) unrarFiles(tabID); else runNextStep(tabID);
        break;
    case ProcessStep::UnrarAutoDeleteFiles:
        m_processStepManager->setStep(tabID, ProcessStep::SysCommands);
        if(settingsWindow->_unrarAutoEtract && settingsWindow->_unrarAutoDelete) unrarDeleteFiles(tabID); else runNextStep(tabID);
        break;
    case ProcessStep::SysCommands:
        m_processStepManager->setStep(tabID, ProcessStep::ChkAllDownloads);
        startSystemCommands(tabID);
        break;
    case ProcessStep::ChkAllDownloads:
        m_processStepManager->setStep(tabID, ProcessStep::Finished);
        chkAllTabDownloadsAreDone();
        break;
    case ProcessStep::Finished:
        addLogText(tabID + tr(": Alles fertig!"));
        if(QWidget *w = ui->tabWidget->findChild<QWidget *>(tabID))
            if(QLabel *lbl = w->findChild<QLabel *>("mStatusText")) lbl->setText(tr("Alles fertig!"));
        m_processStepManager->removeWorkflow(tabID);
        break;
    }
}

void SFDLSauger::closeTabById(const QString &id)
{
    int index = -1;
    for (int i = 0; i < ui->tabWidget->count(); ++i)
        if (ui->tabWidget->tabToolTip(i) == id) { index = i; break; }
    if (index < 0) return;

    QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(id);
    if (!widget1) return;

    stopDownload(id);
    m_crcSfvManager->stopAll(id);
    m_unrarManager->stopAll(id);

    if (auto *m = m_tabModels.take(id)) m->deleteLater();
    if (auto *sm = m_statusModels.take(id)) sm->deleteLater();
    if (auto *dm = m_dataModels.take(id)) dm->deleteLater();

    for (int i = g_SFVTimer.size() - 1; i >= 0; --i)
    {
        QTimer *t = g_SFVTimer.at(i);
        if (t && id == t->objectName()) { t->stop(); g_SFVTimer.removeAt(i); t->deleteLater(); }
    }

    widget1->deleteLater();
    ui->tabWidget->removeTab(index);
}

void SFDLSauger::on_actionVideo_Encoder_triggered()
{
    if (!m_transcodeDlg) { m_transcodeDlg = new TranscodeDialog(this); m_transcodeDlg->setAttribute(Qt::WA_DeleteOnClose); }
    m_transcodeDlg->show(); m_transcodeDlg->raise(); m_transcodeDlg->activateWindow();
}

void SFDLSauger::on_actionVideo_Player_triggered()
{
    if (!m_playerDlg) {
        m_playerDlg = new VideoPlayerDialog(this);
        m_playerDlg->setAttribute(Qt::WA_DeleteOnClose);
        m_playerDlg->setWindowFlags(m_playerDlg->windowFlags() | Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint);
    }
    m_playerDlg->show(); m_playerDlg->raise(); m_playerDlg->activateWindow();
}
