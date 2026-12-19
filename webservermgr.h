#ifndef WEBSERVERMANAGER_H
#define WEBSERVERMANAGER_H

#include <QObject>
#include <QThread>
#include "webserver.h"

class AppConfig;
class Api;

class WebServerManager : public QObject
{
    Q_OBJECT

public:
    explicit WebServerManager(AppConfig *settings, QObject *parent = nullptr);
    ~WebServerManager();

    void setApi(Api *api);
    void start(const QString &logArchiveHtml);
    void stop();
    bool isRunning() const;

signals:
    void xmlReceived(QString xmlContent, QString fileName);
    void logTextAdded(QString text);
    void statusChanged(bool running);

public slots:
    void forwardAppLog(QString text);

private slots:
    void onWorkerFinished();
    void onThreadFinished();

private:
    AppConfig *m_settings;
    QThread *m_thread;
    WebServerWorker *m_worker;
    Api *m_api = nullptr;
};

#endif // WEBSERVERMANAGER_H
