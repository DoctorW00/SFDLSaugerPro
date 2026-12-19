#include "unrarmgr.h"
#include <QFileInfo>
#include <QDir>

UnrarManager::UnrarManager(QObject *parent)
    : QObject(parent)
    , m_runningUnrar(0)
    , m_useInternal(true)
{
}

UnrarManager::~UnrarManager()
{
    stopAll();
}

void UnrarManager::startUnrar(const QList<UnrarJob> &jobs, bool useInternal, const QString &unrarPath)
{
    #ifdef Q_OS_IOS
        m_useInternal = true;
    #else
        m_useInternal = useInternal;
    #endif
    
    m_unrarPath = unrarPath;

    for (const UnrarJob &job : jobs) {
        m_queue.enqueue(job);
    }

    // Start processing - one job at a time per tab, but multiple tabs can run concurrently
    processNextJob();
}

void UnrarManager::stopAll(const QString &tabId)
{
    if (tabId.isEmpty()) {
        // Clear entire queue
        m_queue.clear();
    } else {
        // Remove only jobs for this tab
        QQueue<UnrarJob> remaining;
        while (!m_queue.isEmpty()) {
            UnrarJob job = m_queue.dequeue();
            if (job.id != tabId) {
                remaining.enqueue(job);
            }
        }
        m_queue = remaining;
    }

    // Stop running threads for the specified tab (or all if empty)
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
        m_externalWorkers.clear();
        m_internalWorkers.clear();
        m_activeThreads.clear();
        m_runningUnrar = 0;
    }
}

void UnrarManager::processNextJob()
{
    // Find next job that doesn't have a running thread for its tab
    while (!m_queue.isEmpty()) {
        UnrarJob job = m_queue.first();

        // Check if there's already a running thread for this tab
        bool hasRunningForTab = false;
        for (const QPointer<QThread> &thread : m_activeThreads) {
            if (thread && thread->property("tabId").toString() == job.id) {
                hasRunningForTab = true;
                break;
            }
        }

        if (hasRunningForTab) {
            // Skip this tab for now, try next job in queue
            QQueue<UnrarJob> remaining;
            while (!m_queue.isEmpty()) {
                UnrarJob j = m_queue.dequeue();
                remaining.enqueue(j);
            }
            m_queue = remaining;
            continue;
        }

        // No running thread for this tab, start the job
        break;
    }

    if (m_queue.isEmpty()) {
        return;
    }

    UnrarJob job = m_queue.dequeue();
    m_runningUnrar++;

    QThread *thread = new QThread(this);
    thread->setProperty("tabId", job.id);

    if (m_useInternal) {
        QStringList data = { job.id, job.filePath, job.extractPath };
        UnrarExtractor *worker = new UnrarExtractor(data);
        worker->moveToThread(thread);
        m_internalWorkers.append(worker);

        connect(worker, &QObject::destroyed, this, [this, worker]() {
            m_internalWorkers.removeOne(worker);
        });

        connect(worker, &UnrarExtractor::updateUnRarProgress, this, [this](const QString &tabId, const QString &fileName, int progress) {
            emit unrarProgress(tabId, fileName, progress);
        }, Qt::QueuedConnection);

        connect(thread, &QThread::started, worker, &UnrarExtractor::startUnRAR);
        connect(worker, &UnrarExtractor::finished, thread, &QThread::quit);
        connect(worker, &UnrarExtractor::finished, worker, &QObject::deleteLater);
        connect(worker, &UnrarExtractor::error, this, [this, job](const QString &message) {
            Q_UNUSED(message);
            // Error handling will be done by SFDLSauger via signal
            emit unrarFinished(job.id);
        }, Qt::QueuedConnection);

    } else if (!m_unrarPath.isEmpty()) {
        QStringList data = { job.id, m_unrarPath, job.filePath, job.extractPath };
        UnRAR *worker = new UnRAR(data);
        worker->moveToThread(thread);
        m_externalWorkers.append(worker);

        connect(worker, &QObject::destroyed, this, [this, worker]() {
            m_externalWorkers.removeOne(worker);
        });

        connect(worker, &UnRAR::updateUnRarProgress, this, [this](const QString &tabId, const QString &fileName, int progress) {
            emit unrarProgress(tabId, fileName, progress);
        }, Qt::QueuedConnection);

        connect(thread, &QThread::started, worker, &UnRAR::startUnRAR);
        connect(worker, &UnRAR::finished, thread, &QThread::quit);
        connect(worker, &UnRAR::error, thread, &QThread::quit);
        connect(worker, &UnRAR::finished, worker, &QObject::deleteLater);
        connect(worker, &UnRAR::error, worker, &QObject::deleteLater);
        connect(worker, &UnRAR::error, this, [this, job](const QString &message) {
            Q_UNUSED(message);
            emit unrarFinished(job.id);
        }, Qt::QueuedConnection);

    } else {
        // No unrar configured - skip to next
        m_runningUnrar--;
        processNextJob();
        return;
    }

    connect(thread, &QThread::finished, this, [this, worker = (m_useInternal ? static_cast<QObject*>(nullptr) : nullptr), thread, job]() {
        Q_UNUSED(worker);
        m_activeThreads.removeOne(thread);
        m_runningUnrar--;

        thread->deleteLater();

        // Process next job if available
        processNextJob();

        // Check if all jobs for this tab are done
        if (!hasPendingJobsForTab(job.id) && !hasRunningThreadsForTab(job.id)) {
            emit unrarFinished(job.id);
        }
    }, Qt::QueuedConnection);

    m_activeThreads.append(thread);
    thread->start();
}

void UnrarManager::onWorkerFinished(QObject *worker, QThread *thread, UnrarJob job)
{
    // Handled by lambda in processNextJob
    Q_UNUSED(worker);
    Q_UNUSED(thread);
    Q_UNUSED(job);
}

bool UnrarManager::hasPendingJobsForTab(const QString &tabId) const
{
    for (const UnrarJob &job : m_queue) {
        if (job.id == tabId) {
            return true;
        }
    }
    return false;
}

bool UnrarManager::hasRunningThreadsForTab(const QString &tabId) const
{
    for (const QPointer<QThread> &thread : m_activeThreads) {
        if (thread && thread->property("tabId").toString() == tabId) {
            return true;
        }
    }
    return false;
}
