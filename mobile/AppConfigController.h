#ifndef APPCONFIGCONTROLLER_H
#define APPCONFIGCONTROLLER_H

#include <QObject>
#include "appconfig.h"

class AppConfigController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString downloadPath READ downloadPath WRITE setDownloadPath NOTIFY downloadPathChanged)
    Q_PROPERTY(int maxDownloads READ maxDownloads WRITE setMaxDownloads NOTIFY maxDownloadsChanged)
    Q_PROPERTY(bool flatDownloads READ flatDownloads WRITE setFlatDownloads NOTIFY flatDownloadsChanged)
    Q_PROPERTY(bool crc32Check READ crc32Check WRITE setCrc32Check NOTIFY crc32CheckChanged)
    Q_PROPERTY(bool sfvCheck READ sfvCheck WRITE setSfvCheck NOTIFY sfvCheckChanged)
    Q_PROPERTY(bool unrarAutoExtract READ unrarAutoExtract WRITE setUnrarAutoExtract NOTIFY unrarAutoExtractChanged)
    Q_PROPERTY(bool unrarAutoDelete READ unrarAutoDelete WRITE setUnrarAutoDelete NOTIFY unrarAutoDeleteChanged)
    Q_PROPERTY(bool autoDownloads READ autoDownloads WRITE setAutoDownloads NOTIFY autoDownloadsChanged)

public:
    explicit AppConfigController(QObject *parent = nullptr);

    const AppConfig &config() const { return m_config; }

    QString downloadPath() const; void setDownloadPath(const QString &);
    int maxDownloads() const; void setMaxDownloads(int);
    bool flatDownloads() const; void setFlatDownloads(bool);
    bool crc32Check() const; void setCrc32Check(bool);
    bool sfvCheck() const; void setSfvCheck(bool);
    bool unrarAutoExtract() const; void setUnrarAutoExtract(bool);
    bool unrarAutoDelete() const; void setUnrarAutoDelete(bool);
    bool autoDownloads() const; void setAutoDownloads(bool);

signals:
    void configChanged();
    void downloadPathChanged();
    void maxDownloadsChanged();
    void flatDownloadsChanged();
    void crc32CheckChanged();
    void sfvCheckChanged();
    void unrarAutoExtractChanged();
    void unrarAutoDeleteChanged();
    void autoDownloadsChanged();

private:
    void loadMobileIni();
    void saveMobileIni() const;
    void saveAndNotify();

    AppConfig m_config;
};

#endif // APPCONFIGCONTROLLER_H

