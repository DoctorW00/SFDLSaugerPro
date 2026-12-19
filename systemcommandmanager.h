#ifndef SYSTEMCOMMANDMANAGER_H
#define SYSTEMCOMMANDMANAGER_H

#include <QObject>
#include <QSet>
#include <QString>
#include <QVector>

struct CustomCommand;

class CommandWorker;

class SystemCommandManager : public QObject
{
    Q_OBJECT

public:
    explicit SystemCommandManager(QObject *parent = nullptr);

    // Start system commands for a tab. Returns true if started, false if already running.
    bool startCommands(const QString& tabId, const QString& downloadPath,
                      const QVector<CustomCommand>& customCommands);

signals:
    void commandStarted(const QString& name);
    void logOutput(const QString& output);
    void allCommandsFinished(const QString& tabId, bool executed);

private slots:
    void onWorkerFinished(bool executed);

private:
    QSet<QString> m_activeCommandIds;
};

#endif // SYSTEMCOMMANDMANAGER_H
