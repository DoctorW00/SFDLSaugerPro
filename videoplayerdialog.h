#pragma once

#include <QDialog>
#include <QMediaPlayer>
#include <QAudioOutput>
#include <QVideoWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QActionGroup>
#include <QTimer>
#include <QPoint>
#include <QElapsedTimer>

namespace Ui {
class VideoPlayerDialog;
}

class VideoPlayerDialog : public QDialog {
    Q_OBJECT

public:
    explicit VideoPlayerDialog(QWidget *parent = nullptr);
    ~VideoPlayerDialog() override;

    void openMedia(const QString &filePath);

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void onOpenFileClicked();
    void onPlayPauseClicked();
    void onStopClicked();
    void onFullscreenClicked();
    void onPlaybackStateChanged(QMediaPlayer::PlaybackState state);
    void onPositionChanged(qint64 positionMs);
    void onDurationChanged(qint64 durationMs);
    void onSliderMoved(int positionMs);
    void onTracksChanged();
    void onCursorPollTick();

private:
    Ui::VideoPlayerDialog *ui;
    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audioOutput = nullptr;
    QMenu *m_audioMenu = nullptr;
    QMenu *m_subtitleMenu = nullptr;
    QActionGroup *m_audioGroup = nullptr;
    QActionGroup *m_subtitleGroup = nullptr;

    QTimer *m_cursorPollTimer = nullptr;
    QElapsedTimer m_idleTimer;
    QPoint m_lastCursorPos;
    bool m_isSliderPressed = false;
    bool m_cursorHidden = false;

    void resizeToVideo(int videoWidth, int videoHeight);
    void showCursor();
    static QString formatDuration(qint64 ms);
};
