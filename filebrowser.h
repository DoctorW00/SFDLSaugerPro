#ifndef FILEBROWSER_H
#define FILEBROWSER_H

#include <QString>

// Full file manager for the host's predefined download directory.
// All paths are relative to the configured download path and are confined to it.
class FileBrowser
{
public:
    static QByteArray list(const QString &relDir);                  // [{name,isDir,size,modified}]
    static QByteArray info(const QString &relPath);                 // {name,isDir,size,modified,path}
    static QByteArray rename(const QString &from, const QString &to);
    static QByteArray remove(const QString &relPath, bool recursive);
    static QByteArray mkdir(const QString &relPath);
    static QByteArray move(const QString &from, const QString &to);
};

#endif // FILEBROWSER_H