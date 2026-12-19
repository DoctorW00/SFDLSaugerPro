#include "appconfig.h"
#include <QSettings>
#include <QStringList>

std::atomic<qint64> AppConfig::globalSpeedLimitBytes{0};
std::atomic<bool> AppConfig::globalDecimalUnits{false};

QString AppConfig::formatBytes(double size)
{
    const bool decimal = globalDecimalUnits.load();
    const double base = decimal ? 1000.0 : 1024.0;
    const QStringList units = decimal ? QStringList{"KB", "MB", "GB", "TB"} : QStringList{"KiB", "MiB", "GiB", "TiB"};

    QString unit("bytes");
    int idx = 0;
    while(size >= base && idx < units.size())
    {
        unit = units.at(idx++);
        size /= base;
    }
    return QString::number(size, 'f', 2) + " " + unit;
}

AppConfig AppConfig::loadFromIni()
{
    AppConfig c;
    QSettings config(QSettings::IniFormat, QSettings::UserScope, "SFDLSaugerPro", "config");

    config.beginGroup("main");
    c._devMode = config.value("devMode", false).toBool();
    c._max_downloads = config.value("max_downloads", 3).toInt();
    c._download_useChunks = config.value("download_useChunks", false).toBool();
    c._sfdl_move_file_to_download = config.value("sfdl_move_file_to_download", false).toBool();
    c._shutdown_pc = config.value("shutdown_pc", false).toBool();
    c._speedreport_create = config.value("speedreport_create", true).toBool();
    c._speedreport_auto_open = config.value("speedreport_auto_open", true).toBool();
    c._speedreport_list_files = config.value("speedreport_list_files", false).toBool();
    c._size_units_decimal = config.value("size_units_decimal", false).toBool();
    c._downloadPath = config.value("downloadPath").toString();
    if(!c._downloadPath.isEmpty() && !c._downloadPath.endsWith("/"))
    {
        c._downloadPath += "/";
    }
    c._sfdlSourcePath = config.value("sfdlSourcePath").toString();
    if(!c._sfdlSourcePath.isEmpty() && !c._sfdlSourcePath.endsWith("/"))
    {
        c._sfdlSourcePath += "/";
    }
    c._ftpRetry = config.value("ftpRetry", true).toBool();
    c._ftpDebug = config.value("ftpDebug", false).toBool();
    c._ftpTimeout = config.value("ftpTimeout", 30).toInt();
    c._ftpTimeoutTransfer = config.value("ftpTimeoutTransfer", 60).toInt();
    c._speedLimitKB = config.value("speedlimit", 0).toLongLong();
    c._lastSFDLpath = config.value("lastSFDLpath").toString();
    if(!c._downloadPath.isEmpty())
    {
        c._flatDownloads = config.value("flatDownloads").toBool();
    }
    config.endGroup();

    config.beginGroup("ftpclients");
    c._ex_path_filezilla = config.value("ex_path_filezilla").toString();
    c._ex_path_ftprush_v2 = config.value("ex_path_ftprush_v2").toString();
    c._ex_path_winscp = config.value("ex_path_winscp").toString();
    c._ex_path_flashfxp = config.value("ex_path_flashfxp").toString();
    config.endGroup();

    config.beginGroup("crc32");
    c._crc32Check = config.value("crc32Check").toBool();
    c._sfvCheck = config.value("sfvCheck").toBool();
    config.endGroup();

    config.beginGroup("unrar");
    if(config.contains("unar_use_internal"))
    {
        c._unrar_user_internal = config.value("unar_use_internal").toBool();
    }
    c._unrarPath = config.value("unrarPath").toString();
    c._unrarAutoEtract = config.value("unrarAutoEtract").toBool();
    c._unrarAutoDelete = config.value("unrarAutoDelete").toBool();
    config.endGroup();

    config.beginGroup("sfdl");
    c._sfdlPasswords = config.value("sfdlPasswords").toStringList();
    c._sfdlPasswords.prepend("mlcboard.com");
    c._sfdlPasswords.removeDuplicates();
    c._excludeFilesFromDownload = config.value("downloadExceptions").toStringList();
    c._excludeFilesFromDownload.removeDuplicates();
    config.endGroup();

    config.beginGroup("ftpproxy");
    c._ftpProxyHost = config.value("ftpProxyHost").toString();
    c._ftpProxyPort = config.value("ftpProxyPort").toString();
    c._ftpProxyUser = config.value("ftpProxyUser").toString();
    c._ftpProxyPass = config.value("ftpProxyPass").toString();
    config.endGroup();

    config.beginGroup("sounds");
    c._play_sound_finish = config.value("playFinishSound").toBool();
    config.endGroup();

    config.beginGroup("filewatcher");
    c._filewatcher = config.value("filewatcher").toBool();
    c._filewatcher_path = config.value("filewatcher_path").toString();
    if(c._filewatcher_path.isEmpty()) { c._filewatcher_path = c._downloadPath; }
    c._filewatcher_interval = config.value("filewatcher_interval").toString();
    if(c._filewatcher_interval.isEmpty()) { c._filewatcher_interval = "2"; }
    config.endGroup();

    config.beginGroup("autodownloads");
    c._auto_downloads = config.value("auto_downloads").toBool();
    config.endGroup();

    config.beginGroup("notifications");
    c._send_notifications = config.value("send_notifications").toBool();
    c._send_email = config.value("send_email").toBool();
    c._email_sender_name = config.value("email_sender_name").toString();
    c._email_sender_mailadress = config.value("email_sende_mailadress").toString();
    c._email_rcv_name = config.value("email_rcv_name").toString();
    c._email_rcv_mailadress = config.value("email_rcv_mailadress").toString();
    c._email_host = config.value("email_host").toString();
    c._email_port = config.value("email_port").toString();
    c._email_username = config.value("email_username").toString();
    c._email_password = config.value("email_password").toString();
    c._send_pushover = config.value("send_pushover").toBool();
    c._pushover_token = config.value("pushover_token").toString();
    c._pushover_user = config.value("pushover_user").toString();
    c._send_pushsafer = config.value("send_pushsafer").toBool();
    c._pushsafer_token = config.value("pushsafer_token").toString();
    config.endGroup();

    config.beginGroup("webserver");
    c._webserver_host = config.value("webserver_host").toString();
    if(c._webserver_host.isEmpty()) { c._webserver_host = "0.0.0.0"; }
    c._webserver_port = config.value("webserver_port").toString();
    if(c._webserver_port.isEmpty()) { c._webserver_port = "8080"; }
    c._webserver_upload_path = config.value("webserver_upload_path").toString();
    if(c._webserver_upload_path.isEmpty()) { c._webserver_upload_path = c._downloadPath; }
    c._webserver_password = config.value("webserver_password").toString();
    c._webserver_autostart = config.value("webserver_autostart").toBool();
    config.endGroup();

    globalDecimalUnits = c._size_units_decimal;
    globalSpeedLimitBytes = c._speedLimitKB * 1024;

    return c;
}