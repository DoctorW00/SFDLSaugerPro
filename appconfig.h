#ifndef APPCONFIG_H
#define APPCONFIG_H

#include <QString>
#include <QStringList>
#include <QVector>
#include <atomic> // NOLINT
#include "commandworker.h"

// Widget-free configuration holder: same QSettings INI as the GUI Settings dialog,
// but no QDialog/QWidget dependency. Used by the headless (-nogui) mode and by
// managers that previously took a Settings* pointer (WebServerManager, NotificationClient).
class AppConfig
{
public:
    // statics previously living in Settings (used by ftpdownload.h / speed reports)
    static std::atomic<qint64> globalSpeedLimitBytes;
    static std::atomic<bool> globalDecimalUnits;
    static QString formatBytes(double size);

    // config (mirrors Settings fields, plain data only)
    QString _lastSFDLpath;
    bool _devMode = false;
    int _max_downloads = 3;
    QString _downloadPath;
    QString _sfdlSourcePath;
    bool _flatDownloads = false;
    bool _crc32Check;
    bool _sfvCheck;
    bool _unrar_user_internal = true;
    QString _unrarPath;
    bool _unrarAutoEtract;
    bool _unrarAutoDelete;
    QStringList _sfdlPasswords;
    QString _ftpProxyHost;
    QString _ftpProxyPort;
    QString _ftpProxyUser;
    QString _ftpProxyPass;
    int _ftpTimeout = 30;
    int _ftpTimeoutTransfer = 60;
    bool _ftpRetry = true;
    bool _ftpDebug = false;
    QStringList _excludeFilesFromDownload;
    bool _play_sound_finish = false;
    bool _sfdl_move_file_to_download = false;
    bool _shutdown_pc = false;
    qint64 _speedLimitKB = 0;
    bool _size_units_decimal = false;
    bool _speedreport_create = true;
    bool _speedreport_auto_open = true;
    bool _speedreport_list_files = false;

    // external ftp clients
    QString _ex_path_filezilla;
    QString _ex_path_ftprush_v2;
    QString _ex_path_winscp;
    QString _ex_path_flashfxp;

    // notifications
    bool _send_notifications = false;

    // email
    bool _send_email = false;
    QString _email_sender_name;
    QString _email_sender_mailadress;
    QString _email_rcv_name;
    QString _email_rcv_mailadress;
    QString _email_host;
    QString _email_port = "465";
    QString _email_username;
    QString _email_password;

    // pushover
    bool _send_pushover = false;
    QString _pushover_token;
    QString _pushover_user;

    // pushsafer
    bool _send_pushsafer = false;
    QString _pushsafer_token;

    // webserver
    bool _webserver_autostart = false;
    QString _webserver_host = "0.0.0.0";
    QString _webserver_port = "8080";
    QString _webserver_upload_path;
    QString _webserver_password;

    // filewatcher
    bool _filewatcher = false;
    QString _filewatcher_path;
    QString _filewatcher_interval = "2";

    // auto downloads
    bool _auto_downloads = false;

    // chunk downloads
    bool _download_useChunks = false;

    // custom commands
    QVector<CustomCommand> customCommands;

    static AppConfig loadFromIni();
};

#endif // APPCONFIG_H