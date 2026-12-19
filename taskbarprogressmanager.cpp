#include "taskbarprogressmanager.h"
#ifdef QT_WIDGETS_LIB
#include <QWidget>
#include <QApplication>
#endif
#include <QPainter>
#include <QWindow>

#ifdef Q_OS_WIN
#include <windows.h>
#include <shobjidl.h>
#include <propkey.h>
#pragma comment(lib, "ole32.lib")
#endif

#ifdef QT_WIDGETS_LIB
TaskbarProgressManager::TaskbarProgressManager(QWidget *parentWindow)
    : QObject(parentWindow), m_parentWindow(parentWindow)
{
    m_baseIcon = m_parentWindow->windowIcon();
    if(m_baseIcon.isNull())
    {
        m_baseIcon = qApp->windowIcon();
    }
}
#endif

TaskbarProgressManager::~TaskbarProgressManager() {}

#ifdef QT_WIDGETS_LIB
#ifdef Q_OS_WIN
void TaskbarProgressManager::initWinTaskbar()
{
    // Nothing to initialize - we use SetForegroundWindow + SendMessage approach
    // or direct COM ITaskbarList3 interface per call
}

void TaskbarProgressManager::updateWinTaskbarProgress(int percentage)
{
    if (!m_parentWindow || !m_parentWindow->windowHandle()) return;

    HWND hwnd = (HWND)m_parentWindow->winId();

    // Use SendMessage with TB_SETMARQUEE or direct progress via ITaskbarList3
    // Simplest: use the Windows 7+ taskbar progress API via COM

    HRESULT hr = CoInitialize(NULL);
    if (hr != S_OK && hr != S_FALSE) return;

    ITaskbarList3 *pTaskbar = nullptr;
    hr = CoCreateInstance(CLSID_TaskbarList, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pTaskbar));
    if (SUCCEEDED(hr)) {
        pTaskbar->HrInit();

        // Set progress state to normal
        pTaskbar->SetProgressState(hwnd, TBPF_NORMAL);
        // Set progress value (0-100)
        pTaskbar->SetProgressValue(hwnd, percentage, 100);

        pTaskbar->Release();
    }

    if (hr == S_OK) CoUninitialize();
}

void TaskbarProgressManager::clearWinTaskbarProgress()
{
    if (!m_parentWindow || !m_parentWindow->windowHandle()) return;

    HWND hwnd = (HWND)m_parentWindow->winId();

    HRESULT hr = CoInitialize(NULL);
    if (hr != S_OK && hr != S_FALSE) return;

    ITaskbarList3 *pTaskbar = nullptr;
    hr = CoCreateInstance(CLSID_TaskbarList, NULL, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pTaskbar));
    if (SUCCEEDED(hr)) {
        pTaskbar->HrInit();

        // Clear progress by setting to 0 and hiding
        pTaskbar->SetProgressState(hwnd, TBPF_NOPROGRESS);
        pTaskbar->SetProgressValue(hwnd, 0, 100);

        pTaskbar->Release();
    }

    if (hr == S_OK) CoUninitialize();
}
#endif
#endif

#ifdef Q_OS_WIN
#ifndef QT_WIDGETS_LIB
void TaskbarProgressManager::initWinTaskbar() { }
void TaskbarProgressManager::updateWinTaskbarProgress(int) { }
void TaskbarProgressManager::clearWinTaskbarProgress() { }
#endif
#endif

#ifdef Q_OS_MACOS
void macSetDockProgress(int percentage);
void macClearDockProgress();
#endif

void TaskbarProgressManager::setProgress(int percentage)
{
    percentage = qBound(0, percentage, 100);

    if (percentage == m_lastPercentage) return;   // unnötige Updates vermeiden
    m_lastPercentage = percentage;

#if defined(Q_OS_WIN)
    updateWinTaskbarProgress(percentage);
#elif defined(Q_OS_MACOS)
    macSetDockProgress(percentage);
#else
    updateDynamicIcon(percentage);
#endif
}

void TaskbarProgressManager::clearProgress()
{
    m_lastPercentage = -1;

#if defined(Q_OS_WIN)
    clearWinTaskbarProgress();
#elif defined(Q_OS_MACOS)
    macClearDockProgress();
#else
#ifdef QT_WIDGETS_LIB
    m_parentWindow->setWindowIcon(m_baseIcon);
    qApp->setWindowIcon(m_baseIcon);
#endif
#endif
}

void TaskbarProgressManager::updateDynamicIcon(int percentage)
{
    QPixmap pixmap = m_baseIcon.pixmap(128, 128);
    if(pixmap.isNull())
    {
        pixmap = QPixmap(128, 128);
        pixmap.fill(Qt::transparent);
    }

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    int barHeight = pixmap.height() * 0.12;
    QRect barRect(0, pixmap.height() - barHeight, pixmap.width(), barHeight);

    painter.fillRect(barRect, QColor(40, 40, 40, 220));

    int progressWidth = (pixmap.width() * percentage) / 100;
    QRect progressRect(0, pixmap.height() - barHeight, progressWidth, barHeight);
    painter.fillRect(progressRect, QColor(76, 175, 80));

    painter.end();

#ifdef QT_WIDGETS_LIB
    m_parentWindow->setWindowIcon(QIcon(pixmap));
    qApp->setWindowIcon(QIcon(pixmap));
#endif
}
