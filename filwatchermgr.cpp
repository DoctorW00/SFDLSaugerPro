#include "filwatchermgr.h"
#include "appconfig.h"

FileWatcherManager::FileWatcherManager(AppConfig *settings, QObject *parent)
    : QObject(parent), m_settings(settings), m_thread(nullptr), m_watcher(nullptr)
{
}

FileWatcherManager::~FileWatcherManager()
{
    stop();
}

void FileWatcherManager::start(const QString &path, const QString &extension, int intervalMs)
{
    if (m_thread && m_thread->isRunning()) return;

    m_thread = new QThread(this);
    m_watcher = new FileWatcher();
    m_watcher->moveToThread(m_thread);

    connect(m_thread, &QThread::finished, this, &FileWatcherManager::onThreadFinished);
    connect(m_watcher, &FileWatcher::fileDetected, this, &FileWatcherManager::fileDetected);

    m_thread->start();

    QMetaObject::invokeMethod(m_watcher, "start",
                              Q_ARG(QString, path),
                              Q_ARG(QString, extension),
                              Q_ARG(int, intervalMs));
}

void FileWatcherManager::stop()
{
    if (!m_thread) return;

    if (m_watcher) {
        QMetaObject::invokeMethod(m_watcher, "stop");
    }

    m_thread->quit();
    if (!m_thread->wait(3000)) {
        m_thread->terminate();
    }

    m_thread = nullptr;
    m_watcher = nullptr;
}

bool FileWatcherManager::isRunning() const
{
    return m_thread && m_thread->isRunning();
}

void FileWatcherManager::updatePath(const QString &newPath)
{
    if (m_watcher) {
        QMetaObject::invokeMethod(m_watcher, "setPath", Q_ARG(QString, newPath));
    }
}

void FileWatcherManager::setInterval(int newIntervalMs)
{
    if (m_watcher) {
        QMetaObject::invokeMethod(m_watcher, "setInterval", Q_ARG(int, newIntervalMs));
    }
}

void FileWatcherManager::onThreadFinished()
{
    if (m_watcher) {
        m_watcher->deleteLater();
        m_watcher = nullptr;
    }
    m_thread = nullptr;
}
