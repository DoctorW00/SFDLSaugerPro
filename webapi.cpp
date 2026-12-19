#include "webapi.h"
#include "sfdlsauger.h"
#include "appconfig.h"
#include "filebrowser.h"
#include "ui_sfdlsauger.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QSettings>
#include <QProgressBar>
#include <QLabel>
#include <QUrl>

static QByteArray jsonOf(const QJsonDocument &doc)
{
    return doc.toJson(QJsonDocument::Compact);
}

// GET/POST /api/settings: expose the whole AppConfig as flat JSON and allow writing it back.
static QByteArray settingsToJson(const AppConfig &c)
{
    QJsonObject o;
    o.insert("devMode", c._devMode);
    o.insert("maxDownloads", c._max_downloads);
    o.insert("downloadUseChunks", c._download_useChunks);
    o.insert("sfdlMoveFileToDownload", c._sfdl_move_file_to_download);
    o.insert("shutdownPc", c._shutdown_pc);
    o.insert("speedreportCreate", c._speedreport_create);
    o.insert("speedreportAutoOpen", c._speedreport_auto_open);
    o.insert("speedreportListFiles", c._speedreport_list_files);
    o.insert("sizeUnitsDecimal", c._size_units_decimal);
    o.insert("downloadPath", c._downloadPath);
    o.insert("sfdlSourcePath", c._sfdlSourcePath);
    o.insert("ftpRetry", c._ftpRetry);
    o.insert("ftpDebug", c._ftpDebug);
    o.insert("ftpTimeout", c._ftpTimeout);
    o.insert("ftpTimeoutTransfer", c._ftpTimeoutTransfer);
    o.insert("speedLimitKB", static_cast<double>(c._speedLimitKB));
    o.insert("lastSFDLpath", c._lastSFDLpath);
    o.insert("flatDownloads", c._flatDownloads);
    o.insert("crc32Check", c._crc32Check);
    o.insert("sfvCheck", c._sfvCheck);
    o.insert("unrarUseInternal", c._unrar_user_internal);
    o.insert("unrarPath", c._unrarPath);
    o.insert("unrarAutoExtract", c._unrarAutoEtract);
    o.insert("unrarAutoDelete", c._unrarAutoDelete);
    o.insert("sfdlPasswords", QJsonArray::fromStringList(c._sfdlPasswords));
    o.insert("excludeFilesFromDownload", QJsonArray::fromStringList(c._excludeFilesFromDownload));
    o.insert("ftpProxyHost", c._ftpProxyHost);
    o.insert("ftpProxyPort", c._ftpProxyPort);
    o.insert("ftpProxyUser", c._ftpProxyUser);
    o.insert("ftpProxyPass", c._ftpProxyPass);
    o.insert("playSoundFinish", c._play_sound_finish);
    o.insert("filewatcher", c._filewatcher);
    o.insert("filewatcherPath", c._filewatcher_path);
    o.insert("filewatcherInterval", c._filewatcher_interval);
    o.insert("autoDownloads", c._auto_downloads);
    o.insert("exPathFilezilla", c._ex_path_filezilla);
    o.insert("exPathFtpRushV2", c._ex_path_ftprush_v2);
    o.insert("exPathWinSCP", c._ex_path_winscp);
    o.insert("exPathFlashFXP", c._ex_path_flashfxp);
    o.insert("sendNotifications", c._send_notifications);
    o.insert("sendEmail", c._send_email);
    o.insert("emailSenderName", c._email_sender_name);
    o.insert("emailSenderMailadress", c._email_sender_mailadress);
    o.insert("emailRcvName", c._email_rcv_name);
    o.insert("emailRcvMailadress", c._email_rcv_mailadress);
    o.insert("emailHost", c._email_host);
    o.insert("emailPort", c._email_port);
    o.insert("emailUsername", c._email_username);
    o.insert("emailPassword", c._email_password);
    o.insert("sendPushover", c._send_pushover);
    o.insert("pushoverToken", c._pushover_token);
    o.insert("pushoverUser", c._pushover_user);
    o.insert("sendPushsafer", c._send_pushsafer);
    o.insert("pushsaferToken", c._pushsafer_token);
    o.insert("webserverAutostart", c._webserver_autostart);
    o.insert("webserverHost", c._webserver_host);
    o.insert("webserverPort", c._webserver_port);
    o.insert("webserverUploadPath", c._webserver_upload_path);
    o.insert("webserverPassword", c._webserver_password);
    QJsonArray cmds;
    for(const CustomCommand &cmd : c.customCommands)
    {
        QJsonObject co;
        co.insert("id", cmd.id);
        co.insert("name", cmd.name);
        co.insert("commandLine", cmd.commandLine);
        co.insert("enabled", cmd.enabled);
        cmds.append(co);
    }
    o.insert("customCommands", cmds);
    return jsonOf(QJsonDocument(o));
}

// Map json key -> (ini group, ini key). Mirrors Settings::saveSettings key names exactly.
struct SettingKey { const char *json; const char *group; const char *ini; };
static const SettingKey settingKeys[] = {
    {"devMode", "main", "devMode"}, {"maxDownloads", "main", "max_downloads"},
    {"downloadUseChunks", "main", "download_useChunks"}, {"sfdlMoveFileToDownload", "main", "sfdl_move_file_to_download"},
    {"shutdownPc", "main", "shutdown_pc"}, {"speedreportCreate", "main", "speedreport_create"},
    {"speedreportAutoOpen", "main", "speedreport_auto_open"}, {"speedreportListFiles", "main", "speedreport_list_files"},
    {"sizeUnitsDecimal", "main", "size_units_decimal"}, {"downloadPath", "main", "downloadPath"},
    {"sfdlSourcePath", "main", "sfdlSourcePath"}, {"ftpRetry", "main", "ftpRetry"},
    {"ftpDebug", "main", "ftpDebug"}, {"ftpTimeout", "main", "ftpTimeout"},
    {"ftpTimeoutTransfer", "main", "ftpTimeoutTransfer"}, {"speedLimitKB", "main", "speedlimit"},
    {"lastSFDLpath", "main", "lastSFDLpath"}, {"flatDownloads", "main", "flatDownloads"},
    {"crc32Check", "crc32", "crc32Check"}, {"sfvCheck", "crc32", "sfvCheck"},
    {"unrarUseInternal", "unrar", "unar_use_internal"}, {"unrarPath", "unrar", "unrarPath"},
    {"unrarAutoExtract", "unrar", "unrarAutoEtract"}, {"unrarAutoDelete", "unrar", "unrarAutoDelete"},
    {"sfdlPasswords", "sfdl", "sfdlPasswords"}, {"excludeFilesFromDownload", "sfdl", "downloadExceptions"},
    {"ftpProxyHost", "ftpproxy", "ftpProxyHost"}, {"ftpProxyPort", "ftpproxy", "ftpProxyPort"},
    {"ftpProxyUser", "ftpproxy", "ftpProxyUser"}, {"ftpProxyPass", "ftpproxy", "ftpProxyPass"},
    {"playSoundFinish", "sounds", "playFinishSound"},
    {"filewatcher", "filewatcher", "filewatcher"}, {"filewatcherPath", "filewatcher", "filewatcher_path"},
    {"filewatcherInterval", "filewatcher", "_filewatcher_interval"},
    {"autoDownloads", "autodownloads", "auto_downloads"},
    {"exPathFilezilla", "ftpclients", "ex_path_filezilla"}, {"exPathFtpRushV2", "ftpclients", "ex_path_ftprush_v2"},
    {"exPathWinSCP", "ftpclients", "ex_path_winscp"}, {"exPathFlashFXP", "ftpclients", "ex_path_flashfxp"},
    {"sendNotifications", "notifications", "send_notifications"}, {"sendEmail", "notifications", "send_email"},
    {"emailSenderName", "notifications", "email_sender_name"}, {"emailSenderMailadress", "notifications", "email_sender_mailadress"},
    {"emailRcvName", "notifications", "email_rcv_name"}, {"emailRcvMailadress", "notifications", "email_rcv_mailadress"},
    {"emailHost", "notifications", "email_host"}, {"emailPort", "notifications", "email_port"},
    {"emailUsername", "notifications", "email_username"}, {"emailPassword", "notifications", "email_password"},
    {"sendPushover", "notifications", "send_pushover"}, {"pushoverToken", "notifications", "pushover_token"},
    {"pushoverUser", "notifications", "pushover_user"}, {"sendPushsafer", "notifications", "send_pushsafer"},
    {"pushsaferToken", "notifications", "pushsafer_token"},
    {"webserverAutostart", "webserver", "webserver_autostart"}, {"webserverHost", "webserver", "webserver_host"},
    {"webserverPort", "webserver", "webserver_port"}, {"webserverUploadPath", "webserver", "webserver_upload_path"},
    {"webserverPassword", "webserver", "webserver_password"},
};

static void applySettingsJson(const QJsonObject &req)
{
    QSettings config(QSettings::IniFormat, QSettings::UserScope, "SFDLSaugerPro", "config");
    for(const SettingKey &k : settingKeys)
    {
        const QString jk = QString::fromUtf8(k.json);
        if(!req.contains(jk)) continue;
        const QJsonValue v = req.value(jk);
        config.beginGroup(QString::fromUtf8(k.group));
        config.setValue(QString::fromUtf8(k.ini), v.toVariant());
        config.endGroup();
    }
    if(req.contains("customCommands"))
    {
        config.beginWriteArray("syscommands/CustomCommands");
        int i = 0;
        for(const QJsonValue &v : req.value("customCommands").toArray())
        {
            const QJsonObject co = v.toObject();
            config.setArrayIndex(i++);
            config.setValue("id", co.value("id").toString());
            config.setValue("name", co.value("name").toString());
            config.setValue("commandLine", co.value("commandLine").toString());
            config.setValue("enabled", co.value("enabled").toBool());
        }
        config.endArray();
    }
    config.sync();
}

QByteArray WebApi::handle(SFDLSauger *gui, const QString &method, const QString &path, const QString &body)
{
    return gui->apiHandle(method, path, body);
}

QByteArray SFDLSauger::apiHandle(const QString &method, const QString &path, const QString &body)
{
    QJsonDocument doc;

    // Strip and parse the query string so GET endpoints can take parameters.
    QString query;
    QString p = path;
    const int q = p.indexOf('?');
    if (q != -1) { query = p.mid(q + 1); p = p.left(q); }
    const QStringList parts = p.split('/', Qt::SkipEmptyParts);
    QJsonObject queryObj;
    for (const QString &kv : query.split('&', Qt::SkipEmptyParts))
    {
        const int eq = kv.indexOf('=');
        if (eq != -1) queryObj.insert(kv.left(eq), QUrl::fromPercentEncoding(kv.mid(eq + 1).toUtf8()));
    }

    // GET /api/config -> {devMode: bool}
    if (parts.size() == 2 && parts[0] == "api" && parts[1] == "config")
    {
        QJsonObject o;
        o.insert("devMode", settingsWindow && settingsWindow->_devMode);
        return jsonOf(QJsonDocument(o));
    }

    // GET /api/settings -> full AppConfig as JSON; POST /api/settings -> write it back.
    if (parts.size() == 2 && parts[0] == "api" && parts[1] == "settings")
    {
        if (method == "GET")
            return settingsToJson(AppConfig::loadFromIni());
        if (method == "POST")
        {
            const QJsonObject req = QJsonDocument::fromJson(body.toUtf8()).object();
            applySettingsJson(req);
            return jsonOf(QJsonDocument::fromJson("{\"ok\":true}"));
        }
    }

    // /api/files/<action>: full file manager over the configured download path.
    if (parts.size() >= 2 && parts[0] == "api" && parts[1] == "files")
    {
        const QString action = parts.value(2);
        QJsonObject req = QJsonDocument::fromJson(body.toUtf8()).object();
        if (action == "list" && method == "GET")
            return FileBrowser::list(queryObj.value("path").toString());
        if (action == "info" && method == "GET")
            return FileBrowser::info(queryObj.value("path").toString());
        if (action == "rename" && method == "POST")
            return FileBrowser::rename(req.value("from").toString(), req.value("to").toString());
        if (action == "delete" && method == "POST")
            return FileBrowser::remove(req.value("path").toString(), req.value("recursive").toBool());
        if (action == "mkdir" && method == "POST")
            return FileBrowser::mkdir(req.value("path").toString());
        if (action == "move" && method == "POST")
            return FileBrowser::move(req.value("from").toString(), req.value("to").toString());
    }

    // expected: /api/sessions[/id[/sub]]
    if (parts.size() < 2 || parts[0] != "api" || parts[1] != "sessions")
        return jsonOf(QJsonDocument::fromJson("{\"error\":\"unknown endpoint\"}"));

    if (parts.size() == 2)
    {
        // GET /api/sessions -> list of download tabs
        QJsonArray arr;
        for (int i = 0; i < ui->tabWidget->count(); ++i)
        {
            const QString id = ui->tabWidget->tabToolTip(i);
            QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(id);
            if (!widget1) continue;

            DownloadSessionModel *model = m_tabModels.value(id);
            QJsonObject o;
            o.insert("id", id);
            o.insert("running", m_downloadManager->getTabDownloadCount(id) > 0);
            if (model)
            {
                o.insert("fileCount", model->getRowCount());
                o.insert("downloadedBytes", static_cast<double>(model->getTotalDownloadedBytes()));
                qint64 total = 0;
                for (int r = 0; r < model->getRowCount(); ++r) total += model->getFileSize(r);
                o.insert("totalBytes", static_cast<double>(total));
            }
            QProgressBar *pb = widget1->findChild<QProgressBar *>("mProgBar");
            if (pb) o.insert("progress", pb->value());
            QLabel *st = widget1->findChild<QLabel *>("mStatusText");
            if (st) o.insert("statusText", st->text());
            arr.append(o);
        }
        doc = QJsonDocument(arr);
        return jsonOf(doc);
    }

    const QString id = parts[2];
    QWidget *widget1 = ui->tabWidget->findChild<QWidget *>(id);
    if (!widget1)
        return jsonOf(QJsonDocument::fromJson("{\"error\":\"unknown session\"}"));

    if (parts.size() == 4)
    {
        const QString sub = parts[3];
        if (sub == "files")
        {
            DownloadSessionModel *model = m_tabModels.value(id);
            if (!model) return jsonOf(QJsonDocument::fromJson("{\"error\":\"no model\"}"));
            QJsonArray arr;
            for (int r = 0; r < model->getRowCount(); ++r)
            {
                QJsonObject o;
                o.insert("index", r);
                QString rawFtp = model->getFileFtpPath(r).split("|").first();
                QString relName = model->getFileDisplayName(r).split("|").first();
                QString ftpDir = dirFromFilePath(rawFtp).at(0);
                ftpDir.replace('\\', '/');
                QString subPath = returnSubPath(ftpDir, id);
                QString relFromDownloadPath = id + "/" + (settingsWindow->_flatDownloads ? QString() : subPath) + "/" + relName;
                o.insert("ftpPath", rawFtp);
                o.insert("downloadPath", relFromDownloadPath);
                o.insert("fileName", relName);
                o.insert("sizeBytes", static_cast<double>(model->getFileSize(r)));
                o.insert("sizeHuman", model->data(model->index(r, DownloadColumn::Col_SizeHuman), Qt::DisplayRole).toString());
                o.insert("checked", model->isFileChecked(r));
                o.insert("progress", model->data(model->index(r, DownloadColumn::Col_ProgressBar), Qt::DisplayRole).toInt());
                o.insert("statusMsg", model->data(model->index(r, DownloadColumn::Col_StatusMsg), Qt::DisplayRole).toString());
                o.insert("statusId", model->getFileStatusId(r));
                o.insert("speed", model->data(model->index(r, DownloadColumn::Col_Speed), Qt::DisplayRole).toString());
                o.insert("bytesRead", static_cast<double>(model->getFileBytesRead(r)));
                o.insert("crc32", model->getFileCrc32(r));
                o.insert("sfv", model->getFileSfv(r));
                arr.append(o);
            }
            return jsonOf(QJsonDocument(arr));
        }
        if (sub == "status")
        {
            SessionStatusModel *sm = m_statusModels.value(id);
            if (!sm) return jsonOf(QJsonDocument::fromJson("{\"error\":\"no status model\"}"));
            QJsonObject o;
            o.insert("id", sm->getId());
            o.insert("downloadName", sm->getDownloadName());
            o.insert("host", sm->getHost());
            o.insert("port", sm->getPort());
            o.insert("user", sm->getUser());
            o.insert("pass", sm->getPass());
            o.insert("totalBytesRaw", sm->getTotalBytesRaw());
            o.insert("totalBytesHuman", sm->getTotalBytesHuman());
            o.insert("loadedBytesRaw", sm->getLoadedBytesRaw());
            o.insert("loadedBytesHuman", sm->getLoadedBytesHuman());
            o.insert("statusMsg", sm->getStatusMsg());
            o.insert("statusId", sm->getStatusId());
            o.insert("timeStart", sm->getTimeStart());
            o.insert("timeLast", sm->getTimeLast());
            o.insert("speed", sm->getSpeed());
            o.insert("timeTotal", sm->getTimeTotal());
            o.insert("timeStop", sm->getTimeStop());
            o.insert("resume", sm->getResume());
            o.insert("sfdlFullPath", sm->getSfdlFullPath());
            QJsonDocument sd(o);
            return jsonOf(sd);
        }
        if (sub == "data")
        {
            SessionDataModel *dm = m_dataModels.value(id);
            if (!dm) return jsonOf(QJsonDocument::fromJson("{\"error\":\"no data model\"}"));
            QJsonArray arr;
            for (int r = 0; r < dm->rowCount(); ++r)
            {
                if (dm->isRowHidden(r)) continue;
                QJsonObject o;
                o.insert("key", dm->data(dm->index(r, 0), Qt::DisplayRole).toString());
                o.insert("value", dm->data(dm->index(r, 1), Qt::DisplayRole).toString());
                arr.append(o);
            }
            return jsonOf(QJsonDocument(arr));
        }
        const QString action = parts[3];
        if (action == "start" && method == "POST")
        {
            startDownload(id, true);
            return jsonOf(QJsonDocument::fromJson("{\"ok\":true}"));
        }
        if (action == "stop" && method == "POST")
        {
            stopDownload(id);
            return jsonOf(QJsonDocument::fromJson("{\"ok\":true}"));
        }
        if (action == "checkboxes" && method == "POST")
        {
            DownloadSessionModel *model = m_tabModels.value(id);
            if (!model) return jsonOf(QJsonDocument::fromJson("{\"error\":\"no model\"}"));
            QJsonObject req = QJsonDocument::fromJson(body.toUtf8()).object();
            if (req.contains("all"))
            {
                const bool all = req.value("all").toBool();
                for (int r = 0; r < model->getRowCount(); ++r) model->setRowChecked(r, all);
            }
            else if (req.contains("rows"))
            {
                QJsonObject rows = req.value("rows").toObject();
                for (auto it = rows.constBegin(); it != rows.constEnd(); ++it)
                    model->setRowChecked(it.key().toInt(), it.value().toBool());
            }
            return jsonOf(QJsonDocument::fromJson("{\"ok\":true}"));
        }
        if (action == "close" && method == "POST")
        {
            closeTabById(id);
            return jsonOf(QJsonDocument::fromJson("{\"ok\":true}"));
        }
    }

    return jsonOf(QJsonDocument::fromJson("{\"error\":\"unknown endpoint\"}"));
}
