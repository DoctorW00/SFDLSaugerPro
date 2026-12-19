#include "filecleanupmanager.h"
#include <QFile>
#include <QDir>
#include <QRegularExpression>
#include <QtConcurrent>

FileCleanupManager::FileCleanupManager(QObject *parent)
    : QObject(parent)
{
}

bool FileCleanupManager::deleteRarFiles(const QString& tabId, const QList<QString>& filePaths,
                                       const QString& downloadPath, bool autoDelete)
{
    Q_UNUSED(tabId);

    if (!autoDelete) {
        return false;
    }

    emit statusChanged(tr("Bereite Entfernen der RAR Dateien vor..."));

    QString basePath = QDir::toNativeSeparators(QDir::cleanPath(downloadPath + "/" + tabId + "/"));
    QRegularExpression rarMatch("(part[0-9]+.rar|.[a-z][0-9]+|.rar)$", QRegularExpression::CaseInsensitiveOption);

    QStringList filesToDelete;
    QStringList fileNamesLog;

    for (const QString& rawPath : filePaths) {
        QStringList tFile = rawPath.split("/");
        QString fileName = tFile.last();

        QRegularExpressionMatch match = rarMatch.match(fileName);
        if (match.hasMatch()) {
            QString fullFilePath = QDir::toNativeSeparators(QDir::cleanPath(basePath + "/" + rawPath));
            filesToDelete.append(fullFilePath);
            fileNamesLog.append(rawPath);
        }
    }

    if (filesToDelete.isEmpty()) {
        emit statusChanged(tr("Keine RAR Dateien zum Löschen gefunden."));
        return false;
    }

    // Use QtConcurrent for parallel deletion
    auto future = QtConcurrent::run([filesToDelete, fileNamesLog]() -> CleanupResult {
        CleanupResult result;
        result.removedCount = 0;

        for (int i = 0; i < filesToDelete.size(); ++i) {
            QString fullPath = filesToDelete.at(i);
            if (QFile::exists(fullPath)) {
                if (QFile::remove(fullPath)) {
                    result.removedCount++;
                } else {
                    result.failedFiles.append(fileNamesLog.at(i));
                }
            }
        }
        return result;
    });

    // Wait for completion and emit result
    CleanupResult result = future.result();
    emit cleanupFinished(result.removedCount, result.failedFiles);

    return true;
}
