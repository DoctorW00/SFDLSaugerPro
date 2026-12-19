#include "mobile/DownloadPathHelper.h"
#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>
#include <QUrl>

DownloadPathHelper::DownloadPathHelper(QObject *parent) : QObject(parent) {}

QString DownloadPathHelper::downloadDir() const
{
#ifdef Q_OS_ANDROID
    return QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
#elif defined(Q_OS_IOS)
    return QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath("Downloads");
#else
    return QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
#endif
}

bool DownloadPathHelper::writable() const
{
    QFileInfo fi(downloadDir());
    return fi.exists() && fi.isWritable();
}

QString DownloadPathHelper::urlToLocalPath(const QUrl &url) const
{
    if (url.isLocalFile())
        return QDir::toNativeSeparators(url.toLocalFile());

    QString str = url.toString();
    if (str.startsWith("content://")) {
        return str;
    }
    return url.path();
}
