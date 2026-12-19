#ifndef PROCESSSTEPMANAGER_H
#define PROCESSSTEPMANAGER_H

#include <QObject>
#include <QMap>

enum class ProcessStep {
    Idle,
    SpeedReport,
    SendNotifications,
    CrcCheck,
    SfvCheck,
    Unrar,
    UnrarAutoDeleteFiles,
    SysCommands,
    ChkAllDownloads,
    Finished
};

struct TabControl {
    ProcessStep currentStep = ProcessStep::Idle;
    bool isPaused = false;
    bool isStopped = false;
    void setNextStep(ProcessStep nextStep) {
        currentStep = nextStep;
    }
};

class ProcessStepManager : public QObject
{
    Q_OBJECT

public:
    explicit ProcessStepManager(QObject *parent = nullptr);
    ~ProcessStepManager();

    // Workflow state management
    void createWorkflow(const QString &tabID);
    bool hasWorkflow(const QString &tabID) const;
    void removeWorkflow(const QString &tabID);

    // Step control
    void setStep(const QString &tabID, ProcessStep step);
    ProcessStep getStep(const QString &tabID) const;

    // Pause/stop control
    void setPaused(const QString &tabID, bool paused);
    bool isPaused(const QString &tabID) const;
    void setStopped(const QString &tabID, bool stopped);
    bool isStopped(const QString &tabID) const;

signals:
    // Emitted when a specific step should be executed
    void executeSpeedReport(const QString &tabID);
    void executeSendNotifications(const QString &tabID);
    void executeCrcCheck(const QString &tabID);
    void executeSfvCheck(const QString &tabID);
    void executeUnrar(const QString &tabID);
    void executeUnrarAutoDeleteFiles(const QString &tabID);
    void executeSysCommands(const QString &tabID);
    void executeChkAllDownloads(const QString &tabID);
    void workflowFinished(const QString &tabID);

private:
    QMap<QString, TabControl> m_tabWorkflows;
};

#endif // PROCESSSTEPMANAGER_H
