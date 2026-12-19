#include "filebrowser.h"
#include "appconfig.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <filesystem>

static QString rootPath()
{
    return AppConfig::loadFromIni()._downloadPath;
}

// Resolve a relative path against the root, rejecting traversal outside it.
static bool resolve(const QString &rel, QString &out)
{
    const QString root = rootPath();
    if (root.isEmpty()) return false;
    QString p = QDir::fromNativeSeparators(rel);
    if (p.startsWith('/') || p.startsWith('\\') || QFileInfo(p).isAbsolute()) return false;
    out = QDir(root).absoluteFilePath(p);
    const QString rootAbs = QDir(root).absolutePath();
    if (!out.startsWith(rootAbs + '/') && out != rootAbs) return false;
    return true;
}

static QByteArray jsonOf(const QJsonObject &o) { return QJsonDocument(o).toJson(QJsonDocument::Compact); }
static QByteArray jsonArr(const QJsonArray &a) { return QJsonDocument(a).toJson(QJsonDocument::Compact); }
static QByteArray err(const QString &msg) { QJsonObject o; o.insert("error", msg); return jsonOf(o); }

QByteArray FileBrowser::list(const QString &relDir)
{
    QString abs;
    if (!resolve(relDir, abs)) return err("invalid path");
    QDir d(abs);
    if (!d.exists()) return err("not found");
    if (!d.isReadable()) return err("not readable");

    // Qt6 static build: QDir::entryInfoList returns empty; enumerate via std::filesystem instead.
    QJsonArray arr;
    std::error_code ec;
    for (const auto &e : std::filesystem::directory_iterator(abs.toStdString(), ec))
    {
        if (ec) break;
        std::filesystem::path p = e.path();
        QFileInfo fi(QString::fromStdString(p.string()));
        if (!fi.exists()) continue;
        QJsonObject o;
        o.insert("name", fi.fileName());
        o.insert("isDir", fi.isDir());
        o.insert("size", static_cast<double>(fi.size()));
        o.insert("modified", fi.lastModified().toString(Qt::ISODate));
        arr.append(o);
    }
    return jsonArr(arr);
}

QByteArray FileBrowser::info(const QString &relPath)
{
    QString abs;
    if (!resolve(relPath, abs)) return err("invalid path");
    QFileInfo fi(abs);
    if (!fi.exists()) return err("not found");

    QJsonObject o;
    o.insert("name", fi.fileName());
    o.insert("isDir", fi.isDir());
    o.insert("size", static_cast<double>(fi.size()));
    o.insert("modified", fi.lastModified().toString(Qt::ISODate));
    o.insert("path", relPath);
    return jsonOf(o);
}

QByteArray FileBrowser::rename(const QString &from, const QString &to)
{
    QString a, b;
    if (!resolve(from, a) || !resolve(to, b)) return err("invalid path");
    QFile f(a);
    if (!f.exists()) return err("not found");
    if (QFile::exists(b)) return err("target exists");
    if (!f.rename(b)) return err("rename failed");
    return err("");
}

QByteArray FileBrowser::remove(const QString &relPath, bool recursive)
{
    QString abs;
    if (!resolve(relPath, abs)) return err("invalid path");
    QFileInfo fi(abs);
    if (!fi.exists()) return err("not found");

    if (fi.isDir())
    {
        QDir d(abs);
        if (!recursive)
        {
            std::error_code ec;
            for (const auto &e : std::filesystem::directory_iterator(abs.toStdString(), ec))
            {
                if (ec) break;
                return err("dir not empty");
            }
        }
        if (!d.removeRecursively()) return err("delete failed");
    }
    else
    {
        QFile f(abs);
        if (!f.remove()) return err("delete failed");
    }
    return err("");
}

QByteArray FileBrowser::mkdir(const QString &relPath)
{
    QString abs;
    if (!resolve(relPath, abs)) return err("invalid path");
    QDir d;
    if (d.mkdir(abs)) return err("");
    return err("mkdir failed");
}

QByteArray FileBrowser::move(const QString &from, const QString &to)
{
    QString a, b;
    if (!resolve(from, a) || !resolve(to, b)) return err("invalid path");
    QFileInfo fi(a);
    if (!fi.exists()) return err("not found");
    if (QFile::exists(b)) return err("target exists");
    std::error_code ec;
    std::filesystem::rename(a.toStdString(), b.toStdString(), ec);
    if (ec) return err("move failed");
    return err("");
}