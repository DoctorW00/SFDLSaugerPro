#include "ftpclientlauncher.h"
#ifndef Q_OS_IOS
#include <QProcess>
#endif
#include <QStringList>

FtpClientLauncher::FtpClientLauncher(QObject *parent)
    : QObject(parent)
{
}

bool FtpClientLauncher::launchGeneric(const QString& program, const QString& url, bool useConnectionArg)
{
    if (program.isEmpty() || url.isEmpty()) {
        return false;
    }

    QStringList arguments;
    if (useConnectionArg) {
        arguments << "-c" << url;
    } else {
        arguments << url;
    }

    #ifndef Q_OS_IOS
    QProcess::startDetached(program, arguments);
    #endif
    return true;
}

bool FtpClientLauncher::launchFileZilla(const QString& program, const QString& host, const QString& port,
                                       const QString& user, const QString& pass, const QString& path)
{
    if (host.isEmpty()) {
        return false;
    }

    QString url = "ftp://" + user + ":" + pass + "@" + host + ":" + port;
    if (!path.isEmpty()) {
        url += path;
    }

    return launchGeneric(program, url);
}

bool FtpClientLauncher::launchWinSCP(const QString& program, const QString& host, const QString& port,
                                    const QString& user, const QString& pass, const QString& path)
{
    if (host.isEmpty()) {
        return false;
    }

    QString url = "ftp://" + user + ":" + pass + "@" + host + ":" + port;
    if (!path.isEmpty()) {
        url += path;
    }

    return launchGeneric(program, url);
}

bool FtpClientLauncher::launchFTPRushV2(const QString& program, const QString& host, const QString& port,
                                       const QString& user, const QString& pass, const QString& path)
{
    if (host.isEmpty()) {
        return false;
    }

    QString url = "ftp://" + user + ":" + pass + "@" + host + ":" + port;
    if (!path.isEmpty()) {
        url += path;
    }

    // FTP Rush uses -c flag for connection string
    return launchGeneric(program, url, true);
}

bool FtpClientLauncher::launchFlashFXP(const QString& program, const QString& host, const QString& port,
                                      const QString& user, const QString& pass, const QString& path)
{
    if (host.isEmpty()) {
        return false;
    }

    QString url = "ftp://" + user + ":" + pass + "@" + host + ":" + port;
    if (!path.isEmpty()) {
        url += path;
    }

    return launchGeneric(program, url);
}
