#ifndef WEBAPI_H
#define WEBAPI_H

#include <QString>
#include <QByteArray>

class SFDLSauger;

// Extracted JSON-API dispatcher for the embedded WebGUI. Kept out of sfdlsauger.cpp
// so the main class stays compact. Friend of SFDLSauger to reach its private members.
class WebApi
{
public:
    static QByteArray handle(SFDLSauger *gui, const QString &method, const QString &path, const QString &body);
};

#endif // WEBAPI_H