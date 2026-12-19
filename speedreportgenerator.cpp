#include "speedreportgenerator.h"
#include <QFile>
#include <QDateTime>
#include <QDesktopServices>
#include <QUrl>
#include <QGuiApplication>

SpeedReportGenerator::SpeedReportGenerator(QObject *parent)
    : QObject(parent)
{
}

bool SpeedReportGenerator::generate(const SpeedReportData& data, const QString& downloadPath,
                                    bool createReport, bool listFiles, bool autoOpen)
{
    // no speedreport
    if (!createReport) {
        return false;
    }

    QString speedreport = downloadPath + "speedreport.txt";
    QString datum = QDateTime::currentDateTime().toString("dd-MM-yyyy hh:mm:ss");

    QFile speedreportFile(speedreport);
    if (speedreportFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        speedreportFile.write("[B]SFDLSauger Pro v");
        speedreportFile.write(QString(APP_VERSION).toUtf8());
        speedreportFile.write(" Speedreport[/B] (");
        speedreportFile.write(datum.toUtf8());
        speedreportFile.write(")\n[HR][/HR]\n");
        speedreportFile.write("[B]Name:[/B] ");
        speedreportFile.write(data.tabId.toUtf8());
        speedreportFile.write("\n");
        speedreportFile.write("[B]Uploader:[/B] ");
        speedreportFile.write(data.uploader.toUtf8());
        speedreportFile.write("\n");
        speedreportFile.write(tr("[B]Bericht:[/B] ").toUtf8());
        speedreportFile.write(QString::number(data.totalFileCount).toUtf8());
        speedreportFile.write(tr(" Dateien (").toUtf8());
        speedreportFile.write(data.sizeLoaded.toUtf8());
        speedreportFile.write(tr("), mit durchschnittlich ").toUtf8());
        speedreportFile.write(data.mbSec.toUtf8());
        speedreportFile.write(tr(" in ").toUtf8());
        speedreportFile.write(data.zeit.toUtf8());
        speedreportFile.write(tr(" geladen!\n").toUtf8());

        // add downloaded files to speedreport
        if (listFiles) {
            speedreportFile.write(tr("[B]Dateien:[/B]\n").toUtf8());
            for (const QString &fileName : data.fileList) {
                speedreportFile.write(fileName.toUtf8() + "\n");
            }
        }

        speedreportFile.write("\n");
        speedreportFile.write(tr("[B]Kommentar:[/B] Besten Dank!\n").toUtf8());
    }
    speedreportFile.close();

    // open speedreport (skip in headless mode — QDesktopServices needs a GUI)
    if (autoOpen && QGuiApplication::instance()) {
        QDesktopServices::openUrl(QUrl("file:///" + speedreport));
    }

    return true;
}
