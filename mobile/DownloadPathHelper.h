#ifndef DOWNLOADPATHHELPER_H
#define DOWNLOADPATHHELPER_H

#include <QObject>
#include <QString>
#include <QUrl>

class DownloadPathHelper : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString downloadDir READ downloadDir NOTIFY downloadDirChanged)
    Q_PROPERTY(bool writable READ writable NOTIFY writableChanged)

public:
    explicit DownloadPathHelper(QObject *parent = nullptr);

    QString downloadDir() const;
    bool writable() const;
    Q_INVOKABLE QString urlToLocalPath(const QUrl &url) const;

signals:
    void downloadDirChanged();
    void writableChanged();
};

#endif // DOWNLOADPATHHELPER_H