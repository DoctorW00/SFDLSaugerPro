#include "mobile/AppConfigController.h"
#include "mobile/DownloadPathHelper.h"
#include <QSettings>
#include <QFileInfo>
#include <QDir>

AppConfigController::AppConfigController(QObject *parent)
    : QObject(parent)
{
    loadMobileIni();
}

void AppConfigController::loadMobileIni()
{
    QSettings ini(QSettings::IniFormat, QSettings::UserScope, "SFDLSaugerProMobile", "config");

    m_config._sfdlPasswords = QStringList{ "mlcboard.com" };

    m_config._unrar_user_internal = true;
    m_config._speedreport_create = true;
    m_config._speedreport_auto_open = false;
    m_config._speedreport_list_files = false;

    m_config._downloadPath = ini.value("downloadPath").toString();
    DownloadPathHelper helper;
    if (m_config._downloadPath.isEmpty() || !QFileInfo::exists(m_config._downloadPath)) {
        m_config._downloadPath = helper.downloadDir();
        QDir().mkpath(m_config._downloadPath);
    }

    m_config._max_downloads = qBound(1, ini.value("maxDownloads", 3).toInt(), 10);
    m_config._flatDownloads = ini.value("flatDownloads", false).toBool();
    m_config._crc32Check = ini.value("crc32Check", false).toBool();
    m_config._sfvCheck = ini.value("sfvCheck", false).toBool();
    m_config._unrarAutoEtract = ini.value("unrarAutoExtract", true).toBool();
    m_config._unrarAutoDelete = ini.value("unrarAutoDelete", false).toBool();
    m_config._auto_downloads = ini.value("autoDownloads", false).toBool();
}

void AppConfigController::saveMobileIni() const
{
    QSettings ini(QSettings::IniFormat, QSettings::UserScope, "SFDLSaugerProMobile", "config");

    ini.setValue("downloadPath", m_config._downloadPath);
    ini.setValue("maxDownloads", m_config._max_downloads);
    ini.setValue("flatDownloads", m_config._flatDownloads);
    ini.setValue("crc32Check", m_config._crc32Check);
    ini.setValue("sfvCheck", m_config._sfvCheck);
    ini.setValue("unrarAutoExtract", m_config._unrarAutoEtract);
    ini.setValue("unrarAutoDelete", m_config._unrarAutoDelete);
    ini.setValue("autoDownloads", m_config._auto_downloads);

    ini.sync();
}

void AppConfigController::saveAndNotify()
{
    m_config._unrar_user_internal = true;
    m_config._speedreport_create = true;
    saveMobileIni();
    emit configChanged();
}

QString AppConfigController::downloadPath() const { return m_config._downloadPath; }
void AppConfigController::setDownloadPath(const QString &v) { if (m_config._downloadPath == v) return; m_config._downloadPath = v; emit downloadPathChanged(); saveAndNotify(); }

int AppConfigController::maxDownloads() const { return m_config._max_downloads; }
void AppConfigController::setMaxDownloads(int v) {
    v = qBound(1, v, 10);
    if (m_config._max_downloads == v) return;
    m_config._max_downloads = v;
    emit maxDownloadsChanged();
    saveAndNotify();
}

bool AppConfigController::flatDownloads() const { return m_config._flatDownloads; }
void AppConfigController::setFlatDownloads(bool v) { if (m_config._flatDownloads == v) return; m_config._flatDownloads = v; emit flatDownloadsChanged(); saveAndNotify(); }

bool AppConfigController::crc32Check() const { return m_config._crc32Check; }
void AppConfigController::setCrc32Check(bool v) { if (m_config._crc32Check == v) return; m_config._crc32Check = v; emit crc32CheckChanged(); saveAndNotify(); }

bool AppConfigController::sfvCheck() const { return m_config._sfvCheck; }
void AppConfigController::setSfvCheck(bool v) { if (m_config._sfvCheck == v) return; m_config._sfvCheck = v; emit sfvCheckChanged(); saveAndNotify(); }

bool AppConfigController::unrarAutoExtract() const { return m_config._unrarAutoEtract; }
void AppConfigController::setUnrarAutoExtract(bool v) { if (m_config._unrarAutoEtract == v) return; m_config._unrarAutoEtract = v; emit unrarAutoExtractChanged(); saveAndNotify(); }

bool AppConfigController::unrarAutoDelete() const { return m_config._unrarAutoDelete; }
void AppConfigController::setUnrarAutoDelete(bool v) { if (m_config._unrarAutoDelete == v) return; m_config._unrarAutoDelete = v; emit unrarAutoDeleteChanged(); saveAndNotify(); }

bool AppConfigController::autoDownloads() const { return m_config._auto_downloads; }
void AppConfigController::setAutoDownloads(bool v) { if (m_config._auto_downloads == v) return; m_config._auto_downloads = v; emit autoDownloadsChanged(); saveAndNotify(); }
