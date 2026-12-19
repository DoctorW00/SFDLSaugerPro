#include "webservermgr.h"
#include "appconfig.h"
#include "api.h"

void WebServerManager::setApi(Api *api)
{
    m_api = api;
}

WebServerManager::WebServerManager(AppConfig *settings, QObject *parent)
    : QObject(parent), m_settings(settings), m_thread(nullptr), m_worker(nullptr)
{
}

WebServerManager::~WebServerManager()
{
    stop();
}

void WebServerManager::start(const QString &logArchiveHtml)
{
    if (m_thread && m_thread->isRunning()) return;

    m_thread = new QThread(this);
    m_worker = new WebServerWorker(m_settings->_webserver_host,
                                   m_settings->_webserver_port.toInt(),
                                   m_api, nullptr, m_settings->_webserver_password);
    m_worker->moveToThread(m_thread);

    connect(m_thread, &QThread::started, m_worker, &WebServerWorker::process);
    connect(m_worker, &WebServerWorker::finished, this, &WebServerManager::onWorkerFinished);
    connect(m_worker, &WebServerWorker::xmlReceived, this, &WebServerManager::xmlReceived);
    connect(m_worker, &WebServerWorker::sendLogText, this, &WebServerManager::logTextAdded);
    connect(m_thread, &QThread::finished, this, &WebServerManager::onThreadFinished);

    // Send log archive to web server on (re)start
    if (!logArchiveHtml.isEmpty()) {
        emit logTextAdded(logArchiveHtml);
    }

    m_thread->start();
    emit statusChanged(true);
}

void WebServerManager::stop()
{
    if (!m_worker) return;

    m_worker->stop();
    m_thread->quit();
    m_thread->wait();

    m_worker = nullptr;
    m_thread = nullptr;

    emit statusChanged(false);
}

bool WebServerManager::isRunning() const
{
    return m_thread && m_thread->isRunning();
}

void WebServerManager::forwardAppLog(QString text)
{
    if (m_worker) m_worker->addLogText(text);
}

void WebServerManager::onWorkerFinished()
{
    // Worker finished, thread will quit via connect in start()
}

void WebServerManager::onThreadFinished()
{
    if (m_worker) {
        m_worker->deleteLater();
        m_worker = nullptr;
    }
    m_thread = nullptr;
}
