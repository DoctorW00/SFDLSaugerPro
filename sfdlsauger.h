#ifndef SFDLSAUGER_H
#define SFDLSAUGER_H

#include "data.h"
#include "ftpdownload.h"
#include "livelogs.h"
#include "about.h"
#include "settings.h"
#include "chatirc.h"
#include "notificationclient.h"
#include "webserver.h"
#include "taskbarprogressmanager.h"
#include "filewatcher.h"
#include <QSoundEffect>
#include <QtConcurrent>

inline void registerMetaTypes()
{
    qRegisterMetaType<gsIrcServerInfo>();
    qRegisterMetaType<gsSocks5ProxyInfo>();
}

#include "crcsfvmanager.h"
#include "unrarmgr.h"
#include "downloadmgr.h"
#include "processstepmgr.h"
#include "webservermgr.h"
#include "filwatchermgr.h"
#include "ftpclientlauncher.h"
#include "speedreportgenerator.h"
#include "systemcommandmanager.h"
#include "filecleanupmanager.h"
#include "downloadsessionmodel.h"
#include "sessionstatusmodel.h"
#include "sessiondatamodel.h"

#include <QMainWindow>
#include <QtWidgets>
#include <QObject>
#include <QInputDialog>
#include <QRegularExpression>
#include <QThread>
#include <QScreen>

#include <QMenu>
#include <QAction>
#include <QMouseEvent>

#include "FileOrganizer.h"
#include "transcodedialog.h"
#include "videoplayerdialog.h"
#include "api.h"

#ifdef QT_DEBUG
    #include <QDebug>
#endif

// ProcessStep enum and TabControl struct are now in processstepmgr.h

namespace Ui
{
    class SFDLSauger;
}

class WebApi;

class SFDLSauger : public QMainWindow
{
    Q_OBJECT
    friend class WebApi;

public:
    explicit SFDLSauger(QWidget *parent = 0);
    ~SFDLSauger();

public slots:
    void loadSFDL(QString file);
    void loadSFDLConsol(int instanceId, QByteArray message);

private slots:
    void addLogText(QString txt);
    void flushLogBuffer();
    void showLogMenu(const QPoint &pos);
    void openLogsDialog();
    int addTab(QString tabText);
    void chkSFDLData(QStringList data, QStringList files);
    void getSFDLData(QStringList data, QStringList files);
    void on_tabWidget_tabCloseRequested(int index);
    void MsgWarning(QString label, QString text);
    QString bytes2Human(double filesize);
    QString seconds_to_DHMS(int duration);
    void quitApp();
    void on_action_ffnen_triggered();
    void on_actionBeenden_triggered();
    void on_actionLogs_anzeigen_triggered();
    void on_actionEinstellungen_triggered();
    void on_action_ber_triggered();
    void devModeSwitch();
    QString checkSameDownloads(QString name);
    void fileTableDoubleClicked(const QModelIndex &index);
    void openCloseSFDLTable();
    void openFileExplorer();
    void chkForExisitingFiles(QString id);
    void updateTotalDownloadSize(QString id);
    void tblItemChanged(const QModelIndex &index);
    void changeCHKBOX(QString id, bool lock);
    void saveWindowStatus();
    void loadWindowStatus();
    QString returnSubPath(QString fullPath, QString splitter);
    QString removeDuplicateSlashes(QString path);
    void openIRCDialog();
    void on_actionIRC_Chat_triggered();
    void on_actionVideo_Encoder_triggered();
    void on_actionVideo_Player_triggered();

    // ftp downloads
    void startDownloadButton();
    void swapStartStopButton(QString id);
    void disableStartStopButton(QString id);
    void startDownload(QString tabID, bool userInitiated = false);
    void stopDownload(QString id = "");
    bool allDownloadsDone(QString id);
    void chkAllTabDownloadsAreDone();
    void createSpeedreport(QString id);
    QStringList dirFromFilePath(QString filePath);
    void updateDownloadProgress(QString tabID, int nRow, qint64 read, qint64 total, bool overwriteTime, bool firstUpdate);
    void updateDownloadFileStatus(QString tabID, int nRow, QString statusMsg, int status);
    void downloadError(QString error);
    void updateChunkedDownloadProgress(QString tabID, int nRow, int chunkIndex, qint64 chunkRead, qint64 totalSize);
    void onChunkFinished(QString tabID, int nRow, int chunkIndex);
    void applyFileStatus(QString tabID, int nRow, QString statusMsg, int status, bool releaseSlot);
    void releaseDownloadSlot(const QString &tabID);
    bool rowHasActiveWorker(const QString &tabID, int row) const;

    // after download task manager
    void runNextStep(const QString& tabID);

    // crc32 & sfv
    void crc32Check(QString id);
    void updateCRC32(QString id, int nRow, QString crc32Data);
    void sfvCheck(QString id);
    void onCrcAllTasksDone(const QString &tabId);

    // unrar
    void unrarFiles(QString id);
    void unrarProgressUpdate(QString id, QString fileName, int progress);
    void unrarDeleteFiles(QString id);

    // ftp clients
    void openInFileZilla();
    void openInFTPRushV2();
    void openInWinSCP();
    void openInFlashFXP();

    // Strukturreformator Button
    void on_actionStrukturreformator_triggered();

    // webserver
    void startWebServer();
    void stopWebServer();
    void handleIncomingSFDL(QString xmlContent, QString fileName);

    // filewatcher
    void startFileWatching();
    void stopFileWatching();
    void updateFileWatching(const QString &newPath, int newInterval);

    // notifications
    void sendNotifications(QString id);

    // system commands
    void startSystemCommands(QString id); // id = tabID

    // shutdown
    void shutdownPC();

    // Close a tab by id (used by the WebGUI close endpoint); same sequence as on_tabWidget_tabCloseRequested without the confirmation dialog.
    void closeTabById(const QString &id);

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    void changeEvent(QEvent *event) override;

signals:
    void logAdded(const QString& htmlLine);
    void doubleClicked();
    void webServerStatusChanged(bool running);
    void webLogAdded(QString htmlLine);

private:
    // JSON-API dispatcher used by the embedded WebGUI. Implementation lives in webapi.cpp
    // (extracted from this file to keep it compact); only WebApi calls it.
    QByteArray apiHandle(const QString &method, const QString &path, const QString &body);

    Ui::SFDLSauger *ui;
    QTextEdit *logsText;
    QStringList m_logBuffer;
    QTimer *m_logFlushTimer = nullptr;
    QList<SFDL> sfdlData;
    int maxTabTextLength = 32;
    QFont defaultFont;
    QWidget *widget;
    QSystemTrayIcon *icon;
    int g_sessionID = 0;
    LiveLogs *logsWindow;
    About *infoWindow;
    Settings *settingsWindow;
    chatIRC *ircChatWindow;
    qint64 g_lastProgressUpdate;

    // ftp downloads - managed by DownloadManager
    DownloadManager *m_downloadManager;

    // Download session models (one per tab)
    QMap<QString, DownloadSessionModel*> m_tabModels;

    // Status/data models (one per tab, for status and data tables)
    QMap<QString, SessionStatusModel*> m_statusModels;
    QMap<QString, SessionDataModel*> m_dataModels;

    // crc32 threads - managed by CrcSfvManager
    int g_maxCRC32 = 4;

    // sfv check timer
    QList<QTimer*> g_SFVTimer;

    // sounds
    QSoundEffect *finishSound;

    // notifications
    NotificationClient *m_notifier;

    // webserver - managed by WebServerManager
    WebServerManager *m_webServerManager;

    // filewatcher - managed by FileWatcherManager
    FileWatcherManager *m_fileWatcherManager;

    // sys commands
    QSet<QString> m_activeCommandIds;

    // (task-bar)icon progress
    TaskbarProgressManager *m_taskbarProgress;

    // CRC/SFV manager
    CrcSfvManager *m_crcSfvManager;

    // Unrar manager
    UnrarManager *m_unrarManager;

    // Process step manager (post-download workflow)
    ProcessStepManager *m_processStepManager;

    // FTP client launcher
    FtpClientLauncher *m_ftpClientLauncher;

    // Speed report generator
    SpeedReportGenerator *m_speedReportGenerator;

    // System command manager
    SystemCommandManager *m_systemCommandManager;

    // File cleanup manager (RAR deletion)
    FileCleanupManager *m_fileCleanupManager;

    // JSON-API bridge for the embedded WebGUI (main-thread side)
    Api *m_api = nullptr;

    // Video Encoder 'n Player
    QPointer<TranscodeDialog> m_transcodeDlg;
    QPointer<VideoPlayerDialog> m_playerDlg;

    // close
    bool m_forceQuit = false;

};

#endif // SFDLSAUGER_H
