#include "webserver.h"
#include "api.h"
#include <QUrl>
#include <QFileInfo>
#include <QBuffer>
#include <QJsonDocument>
#include <QJsonArray>
#include <QDebug>
#include <QMetaObject>
#include <QFuture>
#include <future>

// Direct cross-thread call: the HTTP worker thread calls the main-thread Api object directly.
// A QMutex protects against concurrent access from the HTTP thread.
static QByteArray callApi(Api *api, const QString &method, const QString &path, const QString &body)
{
    return api->handle(method, path, body);
}

WebServerWorker::WebServerWorker(QString host, int port, Api *api, QObject *parent, QString password) : QObject(parent), m_host(host), m_port(port), m_api(api), m_password(password) {}
WebServerWorker::~WebServerWorker() { stop(); }

void WebServerWorker::process()
{
    svr.set_payload_max_length(5 * 1024 * 1024);
    svr.set_read_timeout(5, 0);

    // Cookie-based login gate: every route except the login page itself requires a valid session cookie.
    if(!m_password.isEmpty())
    {
        svr.set_pre_routing_handler([this](const httplib::Request& req, httplib::Response& res) -> httplib::Server::HandlerResponse {
            if(req.path == "/login" || req.path == "/api/login")
                return httplib::Server::HandlerResponse::Unhandled;
            const QString cookie = QString::fromStdString(req.get_header_value("Cookie"));
            if(cookie.contains("auth=" + m_password))
                return httplib::Server::HandlerResponse::Unhandled;
            res.status = 302;
            res.set_header("Location", "/login");
            return httplib::Server::HandlerResponse::Handled;
        });
    }

    // Custom login page: password-only form, no username.
    svr.Get("/login", [](const httplib::Request&, httplib::Response& res) {
        res.status = 200;
        res.set_content("<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title>Login</title>"
            "<style>body{background:#2d2d30;color:#e6e6e6;font-family:'Segoe UI',Arial,sans-serif;display:flex;align-items:center;justify-content:center;height:100vh;margin:0}"
            ".box{background:#252526;border:1px solid #555558;border-radius:8px;padding:32px;text-align:center}"
            "input{background:#1e1e1e;border:1px solid #555558;color:#e6e6e6;padding:8px;border-radius:6px;width:200px}"
            "button{background:#1b5e20;color:#fff;border:none;padding:8px 20px;border-radius:6px;cursor:pointer;margin-top:12px}"
            ".err{color:#c52222;font-size:13px}</style></head>"
            "<body><div class=\"box\"><h2>SFDLSauger Pro WebGUI</h2><p>Passwort eingeben:</p>"
            "<form method=\"post\" action=\"/api/login\"><input type=\"password\" name=\"password\" autofocus><br>"
            "<button type=\"submit\">Anmelden</button></form></div></body></html>", "text/html; charset=utf-8");
    });

    svr.Post("/api/login", [this](const httplib::Request& req, httplib::Response& res) {
        const QString body = QString::fromStdString(req.body);
        int idx = body.indexOf("password=");
        const QString pass = (idx != -1) ? body.mid(idx + 9) : QString();
        if(pass == m_password)
        {
            res.status = 302;
            res.set_header("Set-Cookie", "auth=" + m_password.toStdString() + "; Path=/; HttpOnly; SameSite=Strict");
            res.set_header("Location", "/");
        }
        else
        {
            res.status = 401;
            res.set_content("Falsches Passwort.", "text/plain");
        }
    });

    svr.Get("/", [](const httplib::Request& /*req*/, httplib::Response& res) {
        QFile htmlFile(":/html/index.html");
        QFile imgFile(":/gfx/icon.png");

        if(htmlFile.open(QIODevice::ReadOnly))
        {
            QString htmlContent = QString::fromUtf8(htmlFile.readAll());

            if(imgFile.open(QIODevice::ReadOnly))
            {
                QByteArray imageData = imgFile.readAll();
                QString base64Image = "data:image/png;base64," + imageData.toBase64();

                htmlContent.replace("%%LOGO_BASE64%%", base64Image);
            }

            res.status = 200;
            res.set_content(htmlContent.toStdString(), "text/html; charset=utf-8");
        }
        else
        {
            res.status = 404;
            res.set_content(tr("Seite nicht gefunden!").toStdString(), "text/plain");
        }
    });

    svr.Post("/xml-api", [this](const httplib::Request& req, httplib::Response& res) {
        if(!req.body.empty())
        {
            QString fileName = "unnamed.sfdl";

            if(req.has_header("X-File-Name"))
            {
                QString rawName = QString::fromStdString(req.get_header_value("X-File-Name"));
                fileName = QUrl::fromPercentEncoding(rawName.toUtf8());
                fileName = QString::fromStdString(httplib::sanitize_filename(fileName.toStdString()));
                if(fileName.isEmpty()) fileName = "unnamed.sfdl";
            }

            if(!fileName.toLower().endsWith(".sfdl"))
            {
                res.status = 415; // 415 = unsupported media type
                res.set_content(tr("Ungültiges Dateiformat. Nur .sfdl erlaubt.").toStdString(), "text/plain");
                return;
            }

            emit xmlReceived(QString::fromStdString(req.body), fileName);

            res.status = 200;
            res.set_content(tr("Datei erfolgreich verarbeitet").toStdString(), "text/plain");
        }
        else
        {
            res.status = 400;
            res.set_content(tr("Datei war leer oder beschädigt").toStdString(), "text/plain");
        }
    });

    svr.Get("/api/logs", [this](const httplib::Request&, httplib::Response& res) {
        QJsonArray jsonArray;

        {
            QMutexLocker locker(&m_logMutex);
            for(const QString &log : m_logEntries)
            {
                jsonArray.append(log);
            }
        }

        QJsonDocument doc(jsonArray);
        res.status = 200;
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_content(doc.toJson(QJsonDocument::Compact).toStdString(), "application/json");
    });

    // JSON-API for the WebGUI: /api/sessions and sub-resources.
    auto apiHandler = [this](const httplib::Request& req, httplib::Response& res) {
        if(!m_api) {
            res.status = 500;
            res.set_content("{\"error\":\"api not wired\"}", "application/json");
            return;
        }
        QByteArray out = callApi(m_api, QString::fromStdString(req.method),
                                 QString::fromStdString(req.target), QString::fromStdString(req.body));
        res.status = 200;
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_content(out.toStdString(), "application/json");
    };
    svr.Get(R"(/api/sessions(/.*)?)", apiHandler);
    svr.Post(R"(/api/sessions(/.*)?)", apiHandler);
    svr.Get("/api/config", apiHandler);
    svr.Get("/api/settings", apiHandler);
    svr.Post("/api/settings", apiHandler);
    svr.Get(R"(/api/files(/.*)?)", apiHandler);
    svr.Post(R"(/api/files(/.*)?)", apiHandler);

    // WebGUI static assets (compiled from /webgui into :/html/*)
    auto serveAsset = [](const QString &resPath, const QString &mime) {
        return [resPath, mime](const httplib::Request&, httplib::Response& res) {
            QFile f(resPath);
            if(f.open(QIODevice::ReadOnly))
            {
                res.set_content(f.readAll().toStdString(), mime.toStdString());
            }
            else
            {
                res.status = 404;
            }
        };
    };
    svr.Get("/app.js", serveAsset(":/html/app.js", "text/javascript; charset=utf-8"));
    svr.Get("/style.css", serveAsset(":/html/style.css", "text/css; charset=utf-8"));
    svr.Get("/vendor/vue.global.prod.js", serveAsset(":/html/vendor/vue.global.prod.js", "text/javascript; charset=utf-8"));

    auto deliverIcon = [](const httplib::Request&, httplib::Response& res) {
        QFile imgFile(":/gfx/icon.png");
        if(imgFile.open(QIODevice::ReadOnly))
        {
            res.set_content(imgFile.readAll().toStdString(), "image/png");
        }
        else
        {
            res.status = 404;
        }
    };

    svr.Get("/favicon.ico", deliverIcon);
    svr.Get("/apple-touch-icon.png", deliverIcon);

    svr.set_error_handler([](const httplib::Request& req, httplib::Response& res) {
        auto fmt = "<p>Error Status: <span style='color:red;'>%d</span></p>";
        char buf[BUFSIZ];
        snprintf(buf, sizeof(buf), fmt, res.status);
        res.set_content(buf, "text/html");
    });

    QString niceHost = "localhost";
    if(m_host != "0.0.0.0")
    {
        niceHost = m_host;
    }

    svr.set_exception_handler([](const httplib::Request& req, httplib::Response& res, std::exception_ptr ep) {
        auto fmt = "<h1>Error 500</h1><p>%s</p>";
        char buf[BUFSIZ];
        try {
            std::rethrow_exception(ep);
        } catch (std::exception &e) {
            snprintf(buf, sizeof(buf), fmt, e.what());
        } catch (...) {
            snprintf(buf, sizeof(buf), fmt, "Unknown Exception");
        }
        res.set_content(buf, "text/html");
        res.status = httplib::StatusCode::InternalServerError_500;
    });

    emit sendLogText(tr("Webserver gestartet <a href=\"http://%1:%2" "/\">http://%1:%2/</a>").arg(niceHost, QString::number(m_port)));
    std::string hostStr = m_host.toStdString();
    int port = m_port;
    std::thread([this, hostStr, port]() {
        if(!svr.listen(hostStr.c_str(), port))
        {
            emit sendLogText(tr("FEHLER: Port %1 belegt.").arg(QString::number(port)));
        }
        emit sendLogText(tr("Webserver wurde beendet."));
        emit finished();
    }).detach();

}

void WebServerWorker::stop()
{
    if(svr.is_running())
    {
        svr.stop();
    }
}

void WebServerWorker::addLogText(QString txt)
{
    QMutexLocker locker(&m_logMutex);
    m_logEntries.append(txt);
    while(m_logEntries.size() > 100)
    {
        m_logEntries.removeFirst();
    }
}
