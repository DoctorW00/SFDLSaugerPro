#include "processstepmgr.h"

ProcessStepManager::ProcessStepManager(QObject *parent) : QObject(parent)
{
}

ProcessStepManager::~ProcessStepManager()
{
}

void ProcessStepManager::createWorkflow(const QString &tabID)
{
    if(!m_tabWorkflows.contains(tabID)) {
        m_tabWorkflows[tabID] = TabControl();
    }
}

bool ProcessStepManager::hasWorkflow(const QString &tabID) const
{
    return m_tabWorkflows.contains(tabID);
}

void ProcessStepManager::removeWorkflow(const QString &tabID)
{
    m_tabWorkflows.remove(tabID);
}

void ProcessStepManager::setStep(const QString &tabID, ProcessStep step)
{
    if(m_tabWorkflows.contains(tabID)) {
        m_tabWorkflows[tabID].currentStep = step;
    }
}

ProcessStep ProcessStepManager::getStep(const QString &tabID) const
{
    return m_tabWorkflows.value(tabID).currentStep;
}

void ProcessStepManager::setPaused(const QString &tabID, bool paused)
{
    if(m_tabWorkflows.contains(tabID)) {
        m_tabWorkflows[tabID].isPaused = paused;
    }
}

bool ProcessStepManager::isPaused(const QString &tabID) const
{
    return m_tabWorkflows.value(tabID).isPaused;
}

void ProcessStepManager::setStopped(const QString &tabID, bool stopped)
{
    if(m_tabWorkflows.contains(tabID)) {
        m_tabWorkflows[tabID].isStopped = stopped;
    }
}

bool ProcessStepManager::isStopped(const QString &tabID) const
{
    return m_tabWorkflows.value(tabID).isStopped;
}
