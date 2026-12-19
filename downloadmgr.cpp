#include "downloadmgr.h"
#include <QThread>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <utility>

DownloadManager::DownloadManager(QObject *parent) : QObject(parent)
{
}

DownloadManager::~DownloadManager()
{
    stopDownloads();
}

void DownloadManager::startDownloads(const QList<DownloadTask> &tasks, int maxDownloads)
{
    m_maxDownloads = maxDownloads;

    for(const DownloadTask &task : tasks)
    {
        if(m_runningDownloads >= m_maxDownloads) break;

        QString id = task.tabID;
        int activeDownload = m_tabDownloads.value(id, 0);

        // Create worker thread and FTPDownload object
        auto thread = new QThread;
        auto worker = new FTPDownload(task.params);

        worker->moveToThread(thread);
        m_workers.append(worker);

        // Connect worker signals to manager slots
        connect(worker, SIGNAL(doProgress(QString,int,qint64,qint64,bool,bool)), this, SLOT(onWorkerProgress(QString,int,qint64,qint64,bool,bool)));
        connect(worker, SIGNAL(statusUpdateFile(QString,int,QString,int)), this, SLOT(onWorkerFileStatus(QString,int,QString,int)));
        connect(worker, SIGNAL(error(QString)), this, SLOT(onWorkerError(QString)));
        connect(worker, SIGNAL(doChunkProgress(QString,int,int,qint64,qint64)), this, SLOT(onWorkerChunkProgress(QString,int,int,qint64,qint64)));
        connect(worker, SIGNAL(chunkFinished(QString,int,int)), this, SLOT(onWorkerChunkFinished(QString,int,int)));
        connect(worker, &FTPDownload::sendLogText, this, [this](const QString &text) { emit logText(text); });

        // Start thread and worker
        connect(thread, SIGNAL(started()), worker, SLOT(process()));
        connect(worker, SIGNAL(finished()), thread, SLOT(quit()));
        connect(thread, &QThread::finished, this, [this, worker, thread, id]() {
            m_workers.removeAll(worker);
            delete worker;
            thread->deleteLater();
            releaseDownloadSlot(id);
            emit slotReleased(id);
        });

        thread->start();

        m_runningDownloads++;
        m_tabDownloads[id] = activeDownload + 1;

        // Emit status update for starting download
        emit fileStatusChanged(id, task.row, "Lade", 1);
    }
}

void DownloadManager::stopDownloads(const QString &tabID)
{
    if(tabID.isEmpty()) {
        // Stop all downloads for all tabs
        m_stoppedTabs.clear();
        for(FTPDownload *w : qAsConst(m_workers))
        {
            if(!w || !w->thread() || !w->thread()->isRunning()) continue;

            disconnect(w, nullptr, this, nullptr);
            QMetaObject::invokeMethod(w, "abort", Qt::QueuedConnection);
        }
    } else {
        // Stop downloads for specific tab
        m_stoppedTabs.insert(tabID);
        m_pendingRestart.remove(tabID);

        for(FTPDownload *w : qAsConst(m_workers))
        {
            if(!w || w->_id != tabID) continue;
            if(!w->thread() || !w->thread()->isRunning()) continue;

            disconnect(w, nullptr, this, nullptr);
            QMetaObject::invokeMethod(w, "abort", Qt::QueuedConnection);
        }
    }

    m_runningDownloads = 0;
}

bool DownloadManager::allDownloadsDone(const QString &tabID) const
{
    // Check if there are any running workers for this tab
    for(FTPDownload *w : m_workers)
    {
        if(!w || w->_id != tabID) continue;
        QThread *t = w->thread();
        if(t && t->isRunning()) return false;
    }
    return true;
}

void DownloadManager::acquireDownloadSlot(const QString &tabID, int count)
{
    m_runningDownloads += count;

    auto it = m_tabDownloads.find(tabID);
    if(it != m_tabDownloads.end()) {
        it.value() += count;
    } else {
        m_tabDownloads[tabID] = count;
    }
}

void DownloadManager::releaseDownloadSlot(const QString &tabID)
{
    if(m_runningDownloads > 0) m_runningDownloads--;

    auto it = m_tabDownloads.find(tabID);
    if(it != m_tabDownloads.end() && it.value() > 0) it.value()--;
}

bool DownloadManager::rowHasActiveWorker(const QString &tabID, int row) const
{
    for(FTPDownload *w : m_workers)
    {
        if(!w || w->_id != tabID || w->_tableRow != row) continue;
        QThread *t = w->thread();
        if(t && t->isRunning()) return true;
    }
    return false;
}

void DownloadManager::onWorkerProgress(QString tabID, int nRow, qint64 read, qint64 total, bool overwriteTime, bool firstUpdate)
{
    emit downloadProgress(tabID, nRow, read, total, overwriteTime, firstUpdate);
}

void DownloadManager::onWorkerFileStatus(QString tabID, int nRow, QString statusMsg, int status)
{
    emit fileStatusChanged(tabID, nRow, statusMsg, status);
}

void DownloadManager::onWorkerError(QString error)
{
    emit downloadErrorOccurred(error);
}

void DownloadManager::onWorkerChunkProgress(QString tabID, int nRow, int chunkIndex, qint64 chunkRead, qint64 totalSize)
{
    emit chunkedDownloadProgress(tabID, nRow, chunkIndex, chunkRead, totalSize);
}

void DownloadManager::onWorkerChunkFinished(QString tabID, int nRow, int chunkIndex)
{
    releaseDownloadSlot(tabID);
    emit chunkFinished(tabID, nRow, chunkIndex);
}

void DownloadManager::registerWorker(FTPDownload *worker)
{
    if(!m_workers.contains(worker)) {
        m_workers.append(worker);
    }
}

void DownloadManager::unregisterWorker(FTPDownload *worker)
{
    m_workers.removeAll(worker);
}

// Tab state management
void DownloadManager::setTabStopped(const QString &tabID, bool stopped)
{
    if(stopped) {
        m_stoppedTabs.insert(tabID);
    } else {
        m_stoppedTabs.remove(tabID);
    }
}

bool DownloadManager::isTabStopped(const QString &tabID) const
{
    return m_stoppedTabs.contains(tabID);
}

void DownloadManager::clearTabStopped(const QString &tabID)
{
    m_stoppedTabs.remove(tabID);
}

// Row session management
void DownloadManager::setRowSession(const QString &key, const RowSession &session)
{
    m_rowSessions[key] = session;
}

DownloadManager::RowSession DownloadManager::getRowSession(const QString &key) const
{
    return m_rowSessions.value(key);
}

void DownloadManager::removeRowSession(const QString &key)
{
    m_rowSessions.remove(key);
}

void DownloadManager::setLastRowUpdate(const QString &key, qint64 timestamp)
{
    m_lastRowUpdate[key] = timestamp;
}

qint64 DownloadManager::getLastRowUpdate(const QString &key) const
{
    return m_lastRowUpdate.value(key, 0);
}

void DownloadManager::removeLastRowUpdate(const QString &key)
{
    m_lastRowUpdate.remove(key);
}

void DownloadManager::clearRowSessionsByPrefix(const QString &prefix)
{
    for(auto it = m_rowSessions.begin(); it != m_rowSessions.end();) {
        if(it.key().startsWith(prefix)) {
            it = m_rowSessions.erase(it);
        } else {
            ++it;
        }
    }
}

void DownloadManager::clearLastRowUpdatesByPrefix(const QString &prefix)
{
    for(auto it = m_lastRowUpdate.begin(); it != m_lastRowUpdate.end();) {
        if(it.key().startsWith(prefix)) {
            it = m_lastRowUpdate.erase(it);
        } else {
            ++it;
        }
    }
}
