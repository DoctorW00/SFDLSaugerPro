#include "unrarextractor.h"

// #include "rar.hpp"
#include <QFile>
#include <QDir>
#include <QDebug>
#include <QFileInfo>
#include <QCoreApplication>
#include <QMetaObject>
#include <QThread>
#include <QTimer>
#include <QDateTime>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#include "dll.hpp"
#ifdef HANDLE
#undef HANDLE
#endif

typedef void* RARHandle;

#ifndef ROADF_UNICODE
#define ROADF_UNICODE 0x0002
#endif

#ifndef ERAR_END_OF_ARCHIVE
#define ERAR_END_OF_ARCHIVE 10
#endif

UnrarExtractor::UnrarExtractor(QStringList data) : data(data)
{
    id = this->data.at(0);
    RARfile = this->data.at(1);
    DestPath = this->data.at(2);
}

UnrarExtractor::~UnrarExtractor(){}

void UnrarExtractor::startUnRAR()
{
    extractArchive(RARfile, DestPath);
}

bool UnrarExtractor::extractArchive(const QString& rarPath, const QString& targetDir)
{
    QString nativeRarPath = QDir::toNativeSeparators(rarPath);
    QString nativeTargetDir = QDir::toNativeSeparators(targetDir);

    RAROpenArchiveDataEx listArchiveData;
    memset(&listArchiveData, 0, sizeof(listArchiveData));

#ifdef Q_OS_WIN
    std::wstring wListPath = nativeRarPath.toStdWString();
    listArchiveData.ArcNameW = const_cast<wchar_t*>(wListPath.c_str());
    listArchiveData.Flags = ROADF_UNICODE;
#else
    QByteArray listPathLocal = QFile::encodeName(nativeRarPath);
    listArchiveData.ArcName = const_cast<char*>(listPathLocal.constData());
#endif

    listArchiveData.OpenMode = RAR_OM_LIST;
    listArchiveData.Callback = UnrarExtractor::unrarCallback;
    listArchiveData.UserData = reinterpret_cast<LPARAM>(this);

    RARHandle hArcList = RAROpenArchiveEx(&listArchiveData);
    if (listArchiveData.OpenResult != ERAR_SUCCESS)
    {
        emit error(tr("Konnte RAR nicht für die Berechnung der Größe öffnen!"));
        return false;
    }

    RARHeaderDataEx listHeader;
    memset(&listHeader, 0, sizeof(listHeader));
    totalBytes = 0;

    while (RARReadHeaderEx(hArcList, &listHeader) == ERAR_SUCCESS)
    {
        quint64 fileSize = static_cast<quint64>(listHeader.UnpSize) + (static_cast<quint64>(listHeader.UnpSizeHigh) << 32);
        totalBytes += fileSize;
        RARProcessFile(hArcList, RAR_SKIP, nullptr, nullptr);
    }
    RARCloseArchive(hArcList);

    RAROpenArchiveDataEx archiveData;
    memset(&archiveData, 0, sizeof(archiveData));

#ifdef Q_OS_WIN
    std::wstring wPath = nativeRarPath.toStdWString();
    archiveData.ArcNameW = const_cast<wchar_t*>(wPath.c_str());
    archiveData.Flags = ROADF_UNICODE;
#else
    QByteArray rarPathLocal = QFile::encodeName(nativeRarPath);
    archiveData.ArcName = const_cast<char*>(rarPathLocal.constData());
#endif

    archiveData.OpenMode = RAR_OM_EXTRACT;
    archiveData.Callback = UnrarExtractor::unrarCallback;
    archiveData.UserData = reinterpret_cast<LPARAM>(this);

    RARHandle hArc = RAROpenArchiveEx(&archiveData);
    if (archiveData.OpenResult != ERAR_SUCCESS)
    {
        emit error(QString(tr("Archive Fehler: %1")).arg(archiveData.OpenResult));
        return false;
    }

    RARSetCallback(hArc, UnrarExtractor::unrarCallback, reinterpret_cast<LPARAM>(this));

    int result;
    RARHeaderDataEx header;
    memset(&header, 0, sizeof(header));
    cumulativeBytes = 0;

    QByteArray targetDirLocal = QFile::encodeName(nativeTargetDir);

    while ((result = RARReadHeaderEx(hArc, &header)) == ERAR_SUCCESS)
    {
#ifdef Q_OS_WIN
        currentFileName = QString::fromWCharArray(header.FileNameW);
#else
        currentFileName = QString::fromLocal8Bit(header.FileName);
#endif
        currentFileTotalBytes = static_cast<quint64>(header.UnpSize) + (static_cast<quint64>(header.UnpSizeHigh) << 32);
        currentFileProcessedBytes = 0;

        int processResult = RARProcessFile(hArc, RAR_EXTRACT, const_cast<char*>(targetDirLocal.constData()), nullptr);

        QCoreApplication::processEvents();

        if (processResult != ERAR_SUCCESS)
        {
            RARCloseArchive(hArc);
            emit error(QString(tr("UnRAR auspacken error: %1")).arg(processResult));
            return false;
        }
        else
        {
            QMutexLocker locker(&mutex);
            currentFileProcessedBytes = currentFileTotalBytes;
            cumulativeBytes += currentFileTotalBytes;
            QMetaObject::invokeMethod(this, [this]() {
                emit updateUnRarProgress(id, currentFileName, 100);
            }, Qt::QueuedConnection);
        }
        QCoreApplication::processEvents();

        currentFileName.clear();
    }

    RARCloseArchive(hArc);

    if (result == ERAR_END_OF_ARCHIVE)
    {
        QMutexLocker locker(&mutex);
        cumulativeBytes = totalBytes;
        QMetaObject::invokeMethod(this, [this]() {
            emit updateUnRarProgress(id, tr("Fertig"), 100);
            emit finished();
        }, Qt::QueuedConnection);
        QCoreApplication::processEvents();
    }
    else
    {
        emit error(QString(tr("UnRAR Archive Fehler: %1")).arg(result));
        return false;
    }

    return true;
}

void UnrarExtractor::handleProgressUpdate()
{
    int progress = 0;
    if(totalBytes > 0)
    {
        progress = static_cast<int>((static_cast<double>(cumulativeBytes) / totalBytes * 100));
    }
    emit updateUnRarProgress(id, currentFileName, progress);
}

int UnrarExtractor::unrarCallback(quint32 msg, qintptr userData, qintptr p1, qintptr p2)
{
    Q_UNUSED(p1);
    Q_UNUSED(p2);

    auto extractor = reinterpret_cast<UnrarExtractor*>(userData);
    if (!extractor) return -1;

    switch (msg)
    {
    case UCM_PROCESSDATA:
    {
        QMutexLocker locker(&extractor->mutex);
        extractor->currentFileProcessedBytes += p2;
        extractor->cumulativeBytes += p2;

        int fileProgress = 0;
        if (extractor->currentFileTotalBytes > 0)
        {
            fileProgress = static_cast<int>(
                (static_cast<double>(extractor->currentFileProcessedBytes) /
                 extractor->currentFileTotalBytes) * 100
                );
        }

        qint64 currentTime = QDateTime::currentMSecsSinceEpoch();
        if (currentTime - extractor->lastUpdateTimestamp > 100 ||
            extractor->currentFileProcessedBytes >= extractor->currentFileTotalBytes)
        {
            extractor->lastUpdateTimestamp = currentTime;
            emit extractor->updateUnRarProgress(
                extractor->id,
                extractor->currentFileName,
                fileProgress
                );
        }
    }
    break;

    case UCM_NEEDPASSWORD:
        emit extractor->error(QObject::tr("Passwortgeschützte RAR Dateien werden nicht unterstützt!"));
        return -1;

    case UCM_CHANGEVOLUMEW:
    case UCM_CHANGEVOLUME:
        return 1;
    }

    return 0;
}
