#ifndef HEADLESSAPP_H
#define HEADLESSAPP_H

#include <QObject>
#include <QJsonObject>
#include <QMap>
#include <QStringList>
#include <QThread>

#include "appconfig.h"
#include "downloadmgr.h"
#include "processstepmgr.h"
#include "webservermgr.h"
#include "speedreportgenerator.h"
#include "unrarmgr.h"
#include "filecleanupmanager.h"
#include "crcsfvmanager.h"
#include "filwatchermgr.h"
#include "systemcommandmanager.h"
#include "notificationclient.h"
#include "commandworker.h"
#include "downloadsessionmodel.h"
#include "sessionstatusmodel.h"
#include "sessiondatamodel.h"

class HeadlessApp : public QObject
{
    Q_OBJECT

public:
    explicit HeadlessApp(QObject *parent = nullptr);
    ~HeadlessApp();

    void init(const AppConfig &config);
    void run();
    void setConfig(const AppConfig &config) { m_config = config; }

    // Web-API dispatcher (called from worker thread via queued invoke)
    QByteArray apiHandle(const QString &method, const QString &path, const QString &body);

    Q_INVOKABLE void loadSFDL(const QString &file);

    // QML bridge accessors for the mobile variant
    Q_INVOKABLE QStringList tabIds() const;
    Q_INVOKABLE QObject *modelForTab(const QString &tab);
    Q_INVOKABLE QObject *statusModelForTab(const QString &tab);
    Q_INVOKABLE QObject *dataModelForTab(const QString &tab);
    Q_INVOKABLE void startTab(const QString &tab);
    Q_INVOKABLE void stopTab(const QString &tab);
    Q_INVOKABLE bool isTabRunning(const QString &tab) const;
    Q_INVOKABLE bool isTabCompleted(const QString &tab) const;

signals:
    void logText(const QString &text);
    void tabChanged();

private slots:
    void chkSFDLData(const QStringList &data, const QStringList &files);
    void getSFDLData(const QStringList &data, const QStringList &files);
    void startDownload(const QString &tabID, bool userInitiated = false);
    void runNextStep();

private:
    struct TabInfo {
        QString name;
        int sessionId = 0;
        bool running = false;
        bool persisted = false; // loaded from disk (previously completed session)
    };

    // Webserver-upload dedup: filenames recently uploaded via /xml-api, so the
    // file watcher does not re-load them as a second "duplicate" session
    void onFileDetectedDedup(const QString &path);
    QSet<QString> m_recentlyUploaded; // fileName -> epoch-ms expiry bookkeeping via m_recentlyUploadedAt
    QMap<QString, qint64> m_recentlyUploadedAt;
    void persistCompletedSessions();
    void loadPersistedSessions();

    // Colored terminal output helpers
    void log(const QString &msg, const QString &color = QString());
    void logOk(const QString &msg);
    void logWarn(const QString &msg);
    void logErr(const QString &msg);

    // Pipeline steps (reproduced from GUI)
    void applyFileStatus(const QString &tabID, int row, int status, const QString &msg);
    bool allDownloadsDone(const QString &tabID);
    void sendNotifications(const QString &tabID);
    void startSystemCommands(const QString &tabID);
    void chkAllTabDownloadsAreDone(const QString &tabID);
    void createSpeedreport(const QString &tabID);
    void crc32Check(const QString &tabID);
    void onCrcAllTasksDone(const QString &tabID);
    void updateCRC32(const QString &tabID, int row, const QString &crc);
    void sfvCheck(const QString &tabID);
    void chkForExisitingFiles(const QString &tabID);
    void unrarDeleteFiles(const QString &tabID);
    void unrarFiles(const QString &tabID);
    void unrarProgressUpdate(const QString &tabID, const QString &fileName, int progress);
    void startWebServer();
    void stopWebServer();
    void handleIncomingSFDL(const QString &content, const QString &fileName);
    void startFileWatching();
    void shutdownPC();
    void bytes2Human(qint64 bytes);
    QString checkSameDownloads(const QString &name);
    QJsonObject sessionSummary(const QString &id) const;

    // Progress update helpers
    void updateDownloadProgress(const QString &tabID, int row, qint64 bytesRead, qint64 totalBytes,
                                 bool overwriteTime, bool firstUpdate);
    void updateChunkedDownloadProgress(const QString &tabID, int row, int chunkIndex, qint64 chunkRead, qint64 totalSize);
    void onChunkFinished(const QString &tabID, int row, int chunkIndex);
    void onSlotReleased(const QString &tabID);
    void updateDownloadFileStatus(const QString &tabID, int row, const QString &msg, int status);
    void downloadError(const QString &error);

    AppConfig m_config;
    DownloadManager *m_downloadManager;
    ProcessStepManager *m_processStepManager;
    WebServerManager *m_webServerManager;
    SpeedReportGenerator *m_speedReportGenerator;
    UnrarManager *m_unrarManager;
    FileCleanupManager *m_fileCleanupManager;
    CrcSfvManager *m_crcSfvManager;
    FileWatcherManager *m_fileWatcherManager;
    SystemCommandManager *m_systemCommandManager;
    NotificationClient *m_notificationClient;

    QMap<QString, DownloadSessionModel*> m_tabModels;
    QMap<QString, SessionStatusModel*> m_statusModels;
    QMap<QString, SessionDataModel*> m_dataModels;
    QMap<QString, TabInfo> m_tabInfos;

    int g_sessionID = 0;
    bool m_running = false;
};

#endif // HEADLESSAPP_H