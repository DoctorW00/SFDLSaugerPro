#ifndef CRCSFVMANAGER_H
#define CRCSFVMANAGER_H

#include <QObject>
#include <QThread>
#include <QQueue>
#include <QPointer>
#include "crc32.h"

struct CrcTask {
    QString id;
    int row;
    QString filePath;
};

class CrcSfvManager : public QObject
{
    Q_OBJECT

public:
    explicit CrcSfvManager(int maxThreads = 4, QObject *parent = nullptr);
    ~CrcSfvManager();

    // Start CRC checks for a list of tasks (one per file)
    void startCrcCheck(const QList<CrcTask> &tasks);

    // Stop all running CRC threads (optionally only for specific tab)
    void stopAll(const QString &tabId = "");

signals:
    // Emitted when a single file's CRC is calculated
    void crcCalculated(const QString &tabId, int row, const QString &crcValue);

    // Emitted when all tasks for a tab are complete (queue empty + no running threads)
    void allTasksDone(const QString &tabId);

private slots:
    void processNextTask();
    void onWorkerFinished(Crc32 *worker, QThread *thread, CrcTask task);

private:
    int m_runningCrc;
    int m_maxCrc;
    QQueue<CrcTask> m_queue;
    QList<QPointer<Crc32>> m_activeWorkers;
    QList<QPointer<QThread>> m_activeThreads;

    bool hasPendingTasksForTab(const QString &tabId) const;
    bool hasRunningThreadsForTab(const QString &tabId) const;
};

#endif // CRCSFVMANAGER_H
