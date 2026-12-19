#ifndef FTPLISTFILES_H
#define FTPLISTFILES_H

#include <QEventLoop>
#include <QTimer>
#include <qftp.h>
#include <QNetworkProxy>

#ifdef QT_DEBUG
    #include <QDebug>
#endif

class FTPListFiles : public QObject
{
    Q_OBJECT

public:
    explicit FTPListFiles(QObject *parent = nullptr);

public slots:
    void ftpList(QString ip, int port, QString user, QString pass, QString path,
                 QString proxyHost, QString proxyPort, QString proxyUser,
                 QString proxyPass, QStringList data, int timeout, bool ftp_debug, int timeout_transfer);

private slots:
    void setFTP();
    void ftpRawCommandReply(int code, const QString & cmd);
    void ftpCommandStarted(int id);
    void ftpCommandFinished(int commandId, bool error);
    void ftpstateChanged(int state);
    void doListInfo(const QUrlInfo& info);
    void isDone(bool);
    void getFTPIndex(QString ip, int port, QString user, QString pass, QString path, int timeout, int timeout_transfer);
    void listOneDirectory(QString ip, int port, QString user, QString pass, QString path, int timeout, int timeout_transfer);

signals:
    void sendWarning(QString label, QString text);
    void sendLogText(QString text);
    void sendFTPData(QStringList data, QStringList files);

private:
    QFtp *ftp;
    QEventLoop *loop;
    QString baseIP;
    int basePort;
    QString baseUser;
    QString basePass;
    QString basePath;
    QStringList pathList;
    QStringList fileList;
    QString baseSFDL;
    QNetworkProxy proxy;
    QString lastCdPath;
    bool m_hasErrorOccurred;
    int ftp_timeout = 30000;
    int ftp_timeout_trasfer = 60000;
    bool ftpDebug = false;

};

#endif // FTPLISTFILES_H
