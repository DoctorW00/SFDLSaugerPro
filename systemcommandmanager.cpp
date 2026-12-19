#include "systemcommandmanager.h"
#include "ftpdownload.h"  // for CommandWorker
#include <QThread>
#include <QDir>

SystemCommandManager::SystemCommandManager(QObject *parent)
    : QObject(parent)
{
}

bool SystemCommandManager::startCommands(const QString& tabId, const QString& downloadPath,
                                         const QVector<CustomCommand>& customCommands)
{
    if (m_activeCommandIds.contains(tabId)) {
        return false;  // already running for this tab
    }

    m_activeCommandIds.insert(tabId);

    QThread* thread = new QThread();
    QString cleanDLPath = QDir::toNativeSeparators(QDir::cleanPath(downloadPath + "/" + tabId));
    CommandWorker* worker = new CommandWorker(customCommands, cleanDLPath);
    worker->moveToThread(thread);

    connect(thread, &QThread::started, worker, &CommandWorker::startExecution);
    connect(worker, &CommandWorker::commandStarted, this, [this](QString name) {
        emit commandStarted(name);
    });
    connect(worker, &CommandWorker::logOutput, this, [this](QString output) {
        emit logOutput(output);
    });

    // Store tabId in worker for later identification
    worker->setProperty("tabId", tabId);

    connect(worker, &CommandWorker::allCommandsFinished, this, [this, thread, worker](bool executed) {
        QString tabId = worker->property("tabId").toString();
        m_activeCommandIds.remove(tabId);
        emit allCommandsFinished(tabId, executed);
        thread->quit();
        worker->deleteLater();
    });

    connect(thread, &QThread::finished, thread, &QThread::deleteLater);
    thread->start();

    return true;
}

void SystemCommandManager::onWorkerFinished(bool executed)
{
    Q_UNUSED(executed);
}
