#ifndef FILEWATCHERMANAGER_H
#define FILEWATCHERMANAGER_H

#include <QObject>
#include <QThread>
#include "filewatcher.h"

class AppConfig;

class FileWatcherManager : public QObject
{
    Q_OBJECT

public:
    explicit FileWatcherManager(AppConfig *settings, QObject *parent = nullptr);
    ~FileWatcherManager();

    void start(const QString &path, const QString &extension, int intervalMs);
    void stop();
    bool isRunning() const;
    void updatePath(const QString &newPath);
    void setInterval(int newIntervalMs);

signals:
    void fileDetected(QString filePath);

private slots:
    void onThreadFinished();

private:
    AppConfig *m_settings;
    QThread *m_thread;
    FileWatcher *m_watcher;
};

#endif // FILEWATCHERMANAGER_H
