#include "ftplistfiles.h"

FTPListFiles::FTPListFiles(QObject *parent) : QObject(parent) {}

void FTPListFiles::setFTP()
{
    loop = new QEventLoop();

    ftp = new QFtp();
    ftp->setTransferMode(QFtp::Passive);

    connect(ftp, SIGNAL(listInfo(QUrlInfo)), this, SLOT(doListInfo(QUrlInfo)));
    connect(ftp, SIGNAL(done(bool)), this, SLOT(isDone(bool)));
    connect(ftp, SIGNAL(commandStarted(int)), this, SLOT(ftpCommandStarted(int)));
    connect(ftp, SIGNAL(commandFinished(int,bool)), this, SLOT(ftpCommandFinished(int,bool)));
    connect(ftp, &QFtp::ftpResponse, this, &FTPListFiles::ftpRawCommandReply);
    connect(ftp, SIGNAL(stateChanged(int)), this, SLOT(ftpstateChanged(int)));
}

void FTPListFiles::ftpstateChanged(int state)
{
#ifdef QT_DEBUG
    qDebug() << "ftpstateChanged: " << state;
#endif
}

void FTPListFiles::ftpRawCommandReply(int code, const QString &cmd)
{
    if(ftpDebug)
    {
        emit sendLogText(QStringLiteral("%1: [%2] %3").arg(baseSFDL).arg(code).arg(cmd.trimmed()));
    }
}

void FTPListFiles::ftpCommandStarted(int id)
{
#ifdef QT_DEBUG
    if(id == 0)
    {
        #ifdef QT_DEBUG
            qDebug() << "ftp commandStarted (Unconnected) id: " << id;
        #endif
    }

    if(id == 1)
    {
        #ifdef QT_DEBUG
            qDebug() << "ftp commandStarted (HostLookup) id: " << id;
        #endif
    }

    if(id == 2)
    {
        #ifdef QT_DEBUG
            qDebug() << "ftp commandStarted (Connecting) id: " << id;
        #endif
    }

    if(id == 3)
    {
        #ifdef QT_DEBUG
            qDebug() << "ftp commandStarted (Connected) id: " << id;
        #endif
    }

    if(id == 4)
    {
        #ifdef QT_DEBUG
            qDebug() << "ftp commandStarted (LoggedIn) id: " << id;
        #endif
    }

    if(id == 5)
    {
        #ifdef QT_DEBUG
            qDebug() << "ftp commandStarted (Closing) id: " << id;
        #endif
    }
#endif
}

void FTPListFiles::ftpCommandFinished(int commandId, bool error)
{
    Q_UNUSED(commandId);
    Q_UNUSED(error);

    QString commandName;
    QString extraInfo;
    QFtp::Command cmd = ftp->currentCommand();

    switch(cmd)
    {
        case QFtp::None:            commandName = "None"; break;
        case QFtp::SetTransferMode: commandName = "SetTransferMode"; break;
        case QFtp::SetProxy:        commandName = "SetProxy"; break;
        case QFtp::ConnectToHost:   commandName = "ConnectToHost"; break;
        case QFtp::Login:           commandName = "Login"; break;
        case QFtp::Close:           commandName = "Close"; break;
        case QFtp::List:            commandName = "List"; break;
        case QFtp::Cd:
        {
            commandName = "Cd";
            extraInfo = " nach " + lastCdPath;
            break;
        }
        case QFtp::Get:             commandName = "Get"; break;
        case QFtp::Put:             commandName = "Put"; break;
        case QFtp::Remove:          commandName = "Remove"; break;
        case QFtp::Mkdir:           commandName = "Mkdir"; break;
        case QFtp::Rmdir:           commandName = "Rmdir"; break;
        case QFtp::Rename:          commandName = "Rename"; break;
        case QFtp::RawCommand:      commandName = "RawCommand"; break;
        default:                    commandName = "Unbekannter Befehl (" + QString::number(cmd) + ")"; break;
    }

    #ifdef QT_DEBUG
    if(error)
    {
        emit sendLogText(tr("<font color=\"red\">[") + baseSFDL + tr("] FTP-Fehler bei %1 (ID %2): %3</font>")
                             .arg(commandName)
                             .arg(commandId)
                             .arg(ftp->errorString()));
    }
    else
    {
        emit sendLogText(baseSFDL + tr(": %1 erfolgreich (ID %2)").arg(commandName).arg(commandId));
    }
    #endif
}

void FTPListFiles::ftpList(QString ip, int port, QString user, QString pass, QString path,
                           QString proxyHost, QString proxyPort, QString proxyUser,
                           QString proxyPass, QStringList data, int timeout, bool ftp_Debug, int timeout_transfer)
{
    ftpDebug = ftp_Debug;

    // Proxy is configured once on the main thread at startup (see main.cpp).
    // Setting the global application proxy here would race with parallel worker threads.

    if(user.isEmpty())
    {
        user = "anonymous";
    }

    if(pass.isEmpty())
    {
        pass = "anonymous@sfdlsauger.test";
    }

    if(path.isEmpty())
    {
        path = "/";
    }

    baseSFDL = data.value(1).section('|', 1);

    baseIP = ip;
    basePort = port;
    baseUser = user;
    basePass = pass;
    basePath = path;

    lastCdPath = path;

    pathList.clear();
    fileList.clear();

    m_hasErrorOccurred = false;

    if(timeout > 0)
    {
        ftp_timeout = timeout * 1000;
    }
    else
    {
        ftp_timeout = 0;
    }

    if(timeout_transfer > 0)
    {
        ftp_timeout_trasfer = timeout_transfer * 1000;
    }
    else
    {
        ftp_timeout_trasfer = 0;
    }

    getFTPIndex(baseIP, basePort, baseUser, basePass, basePath, ftp_timeout, ftp_timeout_trasfer);

    if(m_hasErrorOccurred)
    {
        fileList.clear();
        emit sendLogText(tr("<font color=\"red\">[") + baseSFDL + tr("] FTP-Index abgebrochen (FTP-Timeout).</font>"));
    }

    emit sendFTPData(data, fileList);
}

void FTPListFiles::getFTPIndex(QString ip, int port, QString user, QString pass, QString path, int timeout, int timeout_transfer)
{
    basePath = path;
    emit sendLogText(baseSFDL + tr(": Lade Inhalt von Pfad: ") + basePath);

    listOneDirectory(ip, port, user, pass, path, timeout, timeout_transfer);

    while(!pathList.isEmpty() && !m_hasErrorOccurred)
    {
        QString getPath = pathList.takeFirst();
        basePath = getPath;
        emit sendLogText(baseSFDL + tr(": Lade Inhalt von Pfad: ") + basePath);
        listOneDirectory(baseIP, basePort, baseUser, basePass, getPath, timeout, timeout_transfer);
    }
}

void FTPListFiles::listOneDirectory(QString ip, int port, QString user, QString pass, QString path, int timeout, int timeout_transfer)
{
    setFTP();

    ftp->setConnectTimeout(timeout);
    ftp->setTransferTimeout(timeout_transfer);

    loop->connect(ftp, SIGNAL(done(bool)), loop, SLOT(quit()));

    // Watchdog: force-quit the nested event loop if FTP stalls (e.g. passive data connection hangs).
    int watchdogMs = (timeout > 0 ? timeout : 30) * 1000 + (timeout_transfer > 0 ? timeout_transfer : 60) * 1000 + 5000;
    QTimer watchdog;
    watchdog.setSingleShot(true);
    watchdog.setInterval(watchdogMs);
    QObject::connect(&watchdog, &QTimer::timeout, loop, &QEventLoop::quit);
    watchdog.start();

    ftp->connectToHost(ip, port);
    ftp->login(user, pass);
    ftp->rawCommand(QStringLiteral("OPTS UTF8 ON"));
    if(!path.isEmpty())
    {
        lastCdPath = path;
        ftp->cd(path);
    }
    ftp->list();

    loop->exec();

    if(ftp)
    {
        ftp->clearPendingCommands();
        ftp->abort();
        ftp->deleteLater();
        ftp = nullptr;
    }

    if(loop)
    {
        loop->deleteLater();
        loop = nullptr;
    }
}

void FTPListFiles::doListInfo(const QUrlInfo& info)
{
    if(info.isFile())
    {
        #ifdef QT_DEBUG
            qDebug() << "isFile: " << info.name() + "|" + QString::number(info.size());
        #endif

        if(basePath.endsWith("/"))
        {
            fileList.append(basePath + info.name() + "|" + QString::number(info.size()));
            emit sendLogText(baseSFDL + ": " + basePath + info.name() + " [" + QString::number(info.size()) + "]");
        }
        else
        {
            fileList.append(basePath + "/" + info.name() + "|" + QString::number(info.size()));
            emit sendLogText(baseSFDL + ": " + basePath + "/" + info.name() + " [" + QString::number(info.size()) + "]");
        }
    }

    if(info.isDir() && info.name() != "." && info.name() != "..")
    {
        #ifdef QT_DEBUG
            qDebug() << "isDir: " << info.name();
        #endif

        if(basePath.endsWith("/"))
        {
            pathList.append(basePath + info.name());
            emit sendLogText(baseSFDL + ": " + basePath + info.name() + " [Verzeichnis]");
        }
        else
        {
            pathList.append(basePath + "/" + info.name());
            emit sendLogText(baseSFDL + ": " + basePath + "/" + info.name() + " [Verzeichnis]");
        }
    }
}

void FTPListFiles::isDone(bool)
{
    if(ftp && ftp->error())
    {
        m_hasErrorOccurred = true;

#ifdef QT_DEBUG
        qDebug() << "FTP Error: " << ftp->error();
        qDebug() << "FTP ErrorString: " << ftp->errorString();
#endif

        if(ftp->error() == QFtp::Timeout)
        {
            emit sendLogText(tr("<font color=\"red\">[") + baseSFDL + tr("] FTP Timeout! Keine Verbindung zum Server.</font>"));
            emit sendWarning(tr("FTP Timeout"), "[" + baseSFDL + "] FTP Timeout! Keine Verbindung zum Server.");
        }
        else
        {
            emit sendLogText(tr("<font color=\"red\">[") + baseSFDL + tr("] FTP Fehler: ") + ftp->errorString() + "</font>");
            emit sendWarning(tr("FTP Fehler"), "[" + baseSFDL + "] " + ftp->errorString());
        }
    }
    else
    {
#ifdef QT_DEBUG
        qDebug() << "Alle FTP Operationen ohne Fehler beendet!";
#endif
    }
}
