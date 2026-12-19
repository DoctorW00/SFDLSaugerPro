#ifndef UNRAR_MANAGER_H
#define UNRAR_MANAGER_H

#include <QObject>
#include <QThread>
#include <QQueue>
#include <QPointer>
#include "unrar.h"
#include "unrarextractor.h"

struct UnrarJob {
    QString id;
    QString filePath;
    QString extractPath;
};

class UnrarManager : public QObject
{
    Q_OBJECT

public:
    explicit UnrarManager(QObject *parent = nullptr);
    ~UnrarManager();

    // Start unrar process for a tab with list of jobs
    void startUnrar(const QList<UnrarJob> &jobs, bool useInternal, const QString &unrarPath);

    // Stop all running unrar threads (optionally only for specific tab)
    void stopAll(const QString &tabId = "");

signals:
    // Emitted when a file's unrar progress updates
    void unrarProgress(const QString &tabId, const QString &fileName, int progress);

    // Emitted when all unrar jobs for a tab are complete
    void unrarFinished(const QString &tabId);

private slots:
    void processNextJob();
    void onWorkerFinished(QObject *worker, QThread *thread, UnrarJob job);

private:
    int m_runningUnrar;
    QQueue<UnrarJob> m_queue;
    QList<QPointer<UnRAR>> m_externalWorkers;
    QList<QPointer<UnrarExtractor>> m_internalWorkers;
    QList<QPointer<QThread>> m_activeThreads;
    bool m_useInternal;
    QString m_unrarPath;

    bool hasPendingJobsForTab(const QString &tabId) const;
    bool hasRunningThreadsForTab(const QString &tabId) const;
};

#endif // UNRAR_MANAGER_H
