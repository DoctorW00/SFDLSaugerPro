#include "api.h"
#include "headlessapp.h"

#ifdef QT_WIDGETS_LIB
#include "sfdlsauger.h"
#include "webapi.h"
#endif

Api::Api(QObject *app, QObject *parent)
    : QObject(parent), m_app(app)
{
}

QByteArray Api::handle(const QString &method, const QString &path, const QString &body)
{
    return doHandle(method, path, body);
}

#ifdef QT_WIDGETS_LIB
GuiApi::GuiApi(SFDLSauger *app, QObject *parent)
    : Api(app, parent), m_gui(app)
{
}

QByteArray GuiApi::doHandle(const QString &method, const QString &path, const QString &body)
{
    return WebApi::handle(m_gui, method, path, body);
}
#endif

HeadlessApi::HeadlessApi(HeadlessApp *app, QObject *parent)
    : Api(app, parent), m_headless(app)
{
}

QByteArray HeadlessApi::doHandle(const QString &method, const QString &path, const QString &body)
{
    return m_headless->apiHandle(method, path, body);
}