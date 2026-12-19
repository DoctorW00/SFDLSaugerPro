#include "crcsfvmanager.h"
#include <QFileInfo>

CrcSfvManager::CrcSfvManager(int maxThreads, QObject *parent)
    : QObject(parent)
    , m_runningCrc(0)
    , m_maxCrc(maxThreads)
{
}

CrcSfvManager::~CrcSfvManager()
{
    stopAll();
}

void CrcSfvManager::startCrcCheck(const QList<CrcTask> &tasks)
{
    for (const CrcTask &task : tasks) {
        m_queue.enqueue(task);
    }

    while (m_runningCrc < m_maxCrc && !m_queue.isEmpty()) {
        processNextTask();
    }
}

void CrcSfvManager::stopAll(const QString &tabId)
{
    if (tabId.isEmpty()) {
        // Clear entire queue
        m_queue.clear();
    } else {
        // Remove only tasks for this tab
        QQueue<CrcTask> remaining;
        while (!m_queue.isEmpty()) {
            CrcTask task = m_queue.dequeue();
            if (task.id != tabId) {
                remaining.enqueue(task);
            }
        }
        m_queue = remaining;
    }

    // Stop running threads
    for (int i = m_activeThreads.size() - 1; i >= 0; --i) {
        QThread *thread = m_activeThreads.at(i);
        if (!thread) continue;

        QString threadTabId = thread->property("tabId").toString();
        if (tabId.isEmpty() || threadTabId == tabId) {
            thread->quit();
            thread->wait();
        }
    }

    if (tabId.isEmpty()) {
        m_activeWorkers.clear();
        m_activeThreads.clear();
        m_runningCrc = 0;
    }
}

void CrcSfvManager::processNextTask()
{
    if (m_queue.isEmpty() || m_runningCrc >= m_maxCrc) {
        return;
    }

    CrcTask task = m_queue.dequeue();
    m_runningCrc++;

    QThread *thread = new QThread(this);
    thread->setProperty("tabId", task.id);

    QStringList data = { task.id, QString::number(task.row), task.filePath };
    Crc32 *worker = new Crc32(data);
    worker->moveToThread(thread);

    m_activeWorkers.append(worker);
    m_activeThreads.append(thread);

    connect(thread, &QThread::started, worker, &Crc32::calculateFromFile);
    connect(worker, &Crc32::updateCRC32data, this, [this](const QString &id, int nRow, const QString &crcValue) {
        emit crcCalculated(id, nRow, crcValue);
    });
    connect(worker, &Crc32::finished, thread, &QThread::quit);

    connect(thread, &QThread::finished, this, [this, worker, thread, task]() {
        m_activeWorkers.removeOne(worker);
        m_activeThreads.removeOne(thread);
        m_runningCrc--;

        worker->deleteLater();
        thread->deleteLater();

        // Start next task if available
        processNextTask();

        // Check if all tasks for this tab are done
        if (!hasPendingTasksForTab(task.id) && !hasRunningThreadsForTab(task.id)) {
            emit allTasksDone(task.id);
        }
    }, Qt::QueuedConnection);

    thread->start();
}

void CrcSfvManager::onWorkerFinished(Crc32 *worker, QThread *thread, CrcTask task)
{
    // This slot is kept for potential future use but the lambda in processNextTask handles completion
    Q_UNUSED(worker);
    Q_UNUSED(thread);
    Q_UNUSED(task);
}

bool CrcSfvManager::hasPendingTasksForTab(const QString &tabId) const
{
    for (const CrcTask &task : m_queue) {
        if (task.id == tabId) {
            return true;
        }
    }
    return false;
}

bool CrcSfvManager::hasRunningThreadsForTab(const QString &tabId) const
{
    for (const QPointer<QThread> &thread : m_activeThreads) {
        if (thread && thread->property("tabId").toString() == tabId) {
            return true;
        }
    }
    return false;
}
