#ifndef SETTINGS_H
#define SETTINGS_H

#include "appconfig.h"
#include "commandworker.h"
#include <QStandardPaths>
#include <QDir>
#include <QFileInfo>
#include <QStorageInfo>
#include <QSettings>
#include <QStringList>
#include <QVector>
#include <atomic> // NOLINT

// --- Static helpers (Widgets-free, usable by mobile target) ---
namespace SettingsStatic {
    static std::atomic<qint64> globalSpeedLimitBytes{0};
    static std::atomic<bool> globalDecimalUnits{false};
}

#ifdef QT_WIDGETS_LIB
#include <QDialog>
#include <QFileDialog>
#include <QMessageBox>
#include <QCloseEvent>
#include <QListWidget>
#include <QSoundEffect>
#include <QTranslator>

class NotificationClient;

namespace Ui
{
    class Settings;
}

class Settings : public QDialog, public AppConfig
{
    Q_OBJECT

public:
    explicit Settings(QWidget *parent = 0);
    ~Settings();

    static std::atomic<qint64> _globalSpeedLimitBytes;
    static std::atomic<bool> _globalDecimalUnits;
    static QString formatBytes(double size);

    void setNotificationSystem(NotificationClient *n) { m_notification = n; }

    // translations
    QString _translation = "de";

    // system commands
    QVector<CustomCommand> getCustomCommands() {
        syncGuiToVector();
        return myCommandList;
    }

public slots:
    void updateButtonText(bool running);
    void changeLanguage(QString localeCode);

private slots:
    QString bytes2Human(double filesize);
    void loadSettings();
    void saveSettings();
    void crc32sfvCheckBoxes();
    void unrarCheckBoxes();
    void on_button_openDownloadPath_clicked();
    void on_btn_new_password_clicked();
    void on_line_new_password_returnPressed();
    void on_btn_del_password_clicked();
    void on_button_openUnrarPath_clicked();
    void on_btn_new_exception_clicked();
    void on_btn_del_exception_clicked();
    void on_line_new_exception_returnPressed();
    bool checkForExisting(QListWidget *listWidget, QString entry);
    void on_button_test_sound_clicked();
    void on_button_email_test_clicked();
    void on_button_pushover_test_clicked();
    void on_button_pushsafer_test_clicked();
    void on_button_webserver_start_clicked();
    void on_combo_language_currentIndexChanged(int index);
    void on_button_fileWatcher_clicked();
    void on_chk_fileWatcher_stateChanged(int arg1);
    void on_chk_webserver_start_autostart_stateChanged(int arg1);
    void on_chk_auto_downloads_stateChanged(int arg1);
    void on_button_webserver_path_clicked();
    void onIpChanged(const QString &newIp);
    void on_button_windows_defender_clicked();
    void on_button_command_add_clicked();
    void on_button_command_remove_clicked();
    void on_list_commands_currentRowChanged(int currentRow);
    void on_line_command_cmd_textChanged(const QString &text);
    void on_line_command_name_textChanged(const QString &text);
    void on_spin_speedlimit_valueChanged(int arg1);
    void on_combo_theme_currentIndexChanged(int index);
    void on_combo_size_units_currentIndexChanged(int index);
    void on_chk_speedreport_files_toggled(bool checked);

protected:
    void closeEvent(QCloseEvent *e) override;
    void changeEvent(QEvent *event) override;

signals:
    void sendLogText(QString txt);
    void requestStartMonitoring();
    void requestStopMonitoring();
    void requestSettingsUpdate(QString path, int interval);
    void webserverStartStop();

private:
    Ui::Settings *ui;
    QSoundEffect *testSound;
    NotificationClient *m_notification = nullptr;
    QTranslator *m_translator;
    QVector<CustomCommand> myCommandList;
    void updateListWidget();
    void syncGuiToVector();

};
#endif // QT_WIDGETS_LIB

#endif // SETTINGS_H