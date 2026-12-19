#ifndef TASKBARPROGRESSMANAGER_H
#define TASKBARPROGRESSMANAGER_H

#include <QObject>
#include <QIcon>
#include <QPixmap>

class QWidget;

class TaskbarProgressManager : public QObject
{
    Q_OBJECT
public:
    explicit TaskbarProgressManager(QWidget *parentWindow);
    ~TaskbarProgressManager();

    void setProgress(int percentage);
    void clearProgress();

private:
    QWidget *m_parentWindow;
    QIcon m_baseIcon;
    int m_lastPercentage = -1;

#ifdef Q_OS_WIN
    void initWinTaskbar();
    void updateWinTaskbarProgress(int percentage);
    void clearWinTaskbarProgress();
#endif

    void updateDynamicIcon(int percentage);
};

#endif // TASKBARPROGRESSMANAGER_H
