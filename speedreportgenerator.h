#ifndef SPEEDREPORTGENERATOR_H
#define SPEEDREPORTGENERATOR_H

#include <QObject>
#include <QString>
#include <QList>

struct SpeedReportData {
    QString tabId;
    QString uploader;
    int totalFileCount;
    QString sizeLoaded;
    QString mbSec;
    QString zeit;
    QList<QString> fileList;
};

class SpeedReportGenerator : public QObject
{
    Q_OBJECT

public:
    explicit SpeedReportGenerator(QObject *parent = nullptr);

    // Generate speed report file and optionally open it
    bool generate(const SpeedReportData& data, const QString& downloadPath,
                 bool createReport, bool listFiles, bool autoOpen);

private:
};

#endif // SPEEDREPORTGENERATOR_H
