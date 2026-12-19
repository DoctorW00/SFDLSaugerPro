#ifndef FTPCLIENTLAUNCHER_H
#define FTPCLIENTLAUNCHER_H

#include <QObject>
#include <QString>

class FtpClientLauncher : public QObject
{
    Q_OBJECT

public:
    explicit FtpClientLauncher(QObject *parent = nullptr);

    // Launch FTP clients with given connection info and program path
    bool launchFileZilla(const QString& program, const QString& host, const QString& port,
                        const QString& user, const QString& pass, const QString& path);
    bool launchWinSCP(const QString& program, const QString& host, const QString& port,
                     const QString& user, const QString& pass, const QString& path);
    bool launchFTPRushV2(const QString& program, const QString& host, const QString& port,
                        const QString& user, const QString& pass, const QString& path);
    bool launchFlashFXP(const QString& program, const QString& host, const QString& port,
                       const QString& user, const QString& pass, const QString& path);

private:
    bool launchGeneric(const QString& program, const QString& url, bool useConnectionArg = false);
};

#endif // FTPCLIENTLAUNCHER_H
