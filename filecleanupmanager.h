#ifndef FILECLEANUPMANAGER_H
#define FILECLEANUPMANAGER_H

#include <QObject>
#include <QString>
#include <QList>

struct CleanupResult {
    int removedCount;
    QList<QString> failedFiles;
};

class FileCleanupManager : public QObject
{
    Q_OBJECT

public:
    explicit FileCleanupManager(QObject *parent = nullptr);

    // Find and delete RAR files for a tab. Returns true if cleanup was performed.
    bool deleteRarFiles(const QString& tabId, const QList<QString>& filePaths,
                       const QString& downloadPath, bool autoDelete);

signals:
    void statusChanged(const QString& message);
    void cleanupFinished(int removedCount, const QList<QString>& failedFiles);
};

#endif // FILECLEANUPMANAGER_H
