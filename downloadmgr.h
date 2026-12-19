#ifndef DOWNLOADMANAGER_H
#define DOWNLOADMANAGER_H

#include <QObject>
#include <QList>
#include <QMap>
#include <QHash>
#include <QSet>
#include "ftpdownload.h"

struct DownloadTask {
    QString tabID;
    int row;
    QStringList params; // Parameters for FTPDownload constructor
};

class DownloadManager : public QObject
{
    Q_OBJECT

public:
    explicit DownloadManager(QObject *parent = nullptr);
    ~DownloadManager();

    // Start downloads for a specific tab with list of tasks
    void startDownloads(const QList<DownloadTask> &tasks, int maxDownloads);

    // Stop downloads (all or specific tab)
    void stopDownloads(const QString &tabID = "");

    // Check if all downloads for a tab are complete
    bool allDownloadsDone(const QString &tabID) const;

    // Acquire a download slot when starting
    void acquireDownloadSlot(const QString &tabID, int count = 1);

    // Release a download slot when done
    void releaseDownloadSlot(const QString &tabID);

    // Check if row has active worker
    bool rowHasActiveWorker(const QString &tabID, int row) const;

    // Register a worker created externally (for migration compatibility)
    void registerWorker(FTPDownload *worker);

    // Unregister a worker when its thread finishes
    void unregisterWorker(FTPDownload *worker);

    // Get list of all workers (for iteration in SFDLSauger)
    QList<FTPDownload*> getWorkers() const { return m_workers; }

    // Tab state management
    void setTabStopped(const QString &tabID, bool stopped);
    bool isTabStopped(const QString &tabID) const;
    void clearTabStopped(const QString &tabID);

    // Pending restart management
    void setPendingRestart(const QString &tabID, bool pending) {
        if(pending) m_pendingRestart.insert(tabID);
        else m_pendingRestart.remove(tabID);
    }
    bool isPendingRestart(const QString &tabID) const { return m_pendingRestart.contains(tabID); }

    // Download count queries
    int getRunningDownloads() const { return m_runningDownloads; }
    int getMaxDownloads() const { return m_maxDownloads; }
    void setMaxDownloads(int max) { m_maxDownloads = max; }
    int getTabDownloadCount(const QString &tabID) const { return m_tabDownloads.value(tabID, 0); }

    // Row session management (for speed calculation)
    struct RowSession { qint64 startMs = 0; qint64 baseRead = 0; };
    void setRowSession(const QString &key, const RowSession &session);
    RowSession getRowSession(const QString &key) const;
    void removeRowSession(const QString &key);
    void clearRowSessionsByPrefix(const QString &prefix);
    void setLastRowUpdate(const QString &key, qint64 timestamp);
    qint64 getLastRowUpdate(const QString &key) const;
    void removeLastRowUpdate(const QString &key);
    void clearLastRowUpdatesByPrefix(const QString &prefix);

signals:
    // Worker log forwarding (FTPDownload::sendLogText → HeadlessApp::log → LogsPage)
    void logText(const QString &text);

    // Download progress update
    void downloadProgress(const QString &tabId, int row, qint64 read, qint64 total, bool overwriteTime, bool firstUpdate);

    // File status changed
    void fileStatusChanged(const QString &tabId, int row, const QString &statusMsg, int status);

    // Chunked download progress
    void chunkedDownloadProgress(const QString &tabId, int row, int chunkIndex, qint64 chunkRead, qint64 totalSize);

    // Chunk finished
    void chunkFinished(const QString &tabId, int row, int chunkIndex);

    // Download error occurred
    void downloadErrorOccurred(const QString &error);

    // All downloads for a tab completed
    void allDownloadsCompleted(const QString &tabID);

    // A download slot was freed — caller should start the next pending download
    void slotReleased(const QString &tabID);

private slots:
    void onWorkerProgress(QString tabID, int nRow, qint64 read, qint64 total, bool overwriteTime, bool firstUpdate);
    void onWorkerFileStatus(QString tabID, int nRow, QString statusMsg, int status);
    void onWorkerError(QString error);
    void onWorkerChunkProgress(QString tabID, int nRow, int chunkIndex, qint64 chunkRead, qint64 totalSize);
    void onWorkerChunkFinished(QString tabID, int nRow, int chunkIndex);

private:
    // Worker pool management
    QList<FTPDownload*> m_workers;
    int m_runningDownloads = 0;
    int m_maxDownloads = 10;
    QMap<QString, int> m_tabDownloads;

    // Per-row session tracking for speed calculation
    QHash<QString, RowSession> m_rowSessions;
    QHash<QString, qint64> m_lastRowUpdate;

    // Tab state tracking
    QSet<QString> m_stoppedTabs;
    QSet<QString> m_pendingRestart;

    // Internal helper to start next download for a tab
    void tryStartNextDownload(const QString &tabID);
};

#endif // DOWNLOADMANAGER_H
