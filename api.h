#ifndef API_H
#define API_H

#include <QObject>
#include <QByteArray>
#include <QString>

class SFDLSauger;
class HeadlessApp;

// JSON-API bridge between the embedded HTTP server (worker thread) and the
// main-thread application object. Handlers run on the main thread via a queued
// invokeMethod; the HTTP worker thread blocks on the result.
class Api : public QObject
{
    Q_OBJECT

public:
    explicit Api(QObject *app, QObject *parent = nullptr);

    QByteArray handle(const QString &method, const QString &path, const QString &body);

protected:
    virtual QByteArray doHandle(const QString &method, const QString &path, const QString &body) = 0;

private:
    QObject *m_app;
};

#ifdef QT_WIDGETS_LIB
class GuiApi : public Api
{
    Q_OBJECT
public:
    explicit GuiApi(SFDLSauger *app, QObject *parent = nullptr);
protected:
    QByteArray doHandle(const QString &method, const QString &path, const QString &body) override;
private:
    SFDLSauger *m_gui;
};
#endif

class HeadlessApi : public Api
{
    Q_OBJECT
public:
    explicit HeadlessApi(HeadlessApp *app, QObject *parent = nullptr);
protected:
    QByteArray doHandle(const QString &method, const QString &path, const QString &body) override;
private:
    HeadlessApp *m_headless;
};

#endif // API_H