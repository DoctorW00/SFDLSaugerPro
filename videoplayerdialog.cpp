#include "videoplayerdialog.h"
#include "ui_videoplayerdialog.h"
#include "videotranscoder.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QMimeData>
#include <QUrl>
#include <QMediaMetaData>
#include <QMouseEvent>
#include <QGuiApplication>
#include <QScreen>
#include <QStyle>
#include <QCursor>

extern "C" {
#include <libavutil/log.h>
}

VideoPlayerDialog::VideoPlayerDialog(QWidget *parent)
    : QDialog(parent), ui(new Ui::VideoPlayerDialog) {
    ui->setupUi(this);
    setAcceptDrops(true);
    setWindowFlags(windowFlags() | Qt::WindowMinimizeButtonHint | Qt::WindowMaximizeButtonHint);

    av_log_set_callback([](void *, int, const char *, va_list) {});
    m_player = new QMediaPlayer(this);
    m_audioOutput = new QAudioOutput(this);
    m_audioOutput->setVolume(0.8f);
    m_player->setAudioOutput(m_audioOutput);
    m_player->setVideoOutput(ui->videoWidget);

    // Drag & Drop und Events auch direkt auf dem VideoWidget abfangen
    ui->videoWidget->setAcceptDrops(true);
    ui->videoWidget->installEventFilter(this);
    ui->videoWidget->setAcceptDrops(true);
    for (QWidget *child : ui->videoWidget->findChildren<QWidget *>()) {
        child->setAcceptDrops(true);
        child->installEventFilter(this);
    }

    // Zuverlässiger Positions-Poller für den Mauszeiger im Vollbild (alle 200 ms)
    m_cursorPollTimer = new QTimer(this);
    m_cursorPollTimer->setInterval(200);
    connect(m_cursorPollTimer, &QTimer::timeout, this, &VideoPlayerDialog::onCursorPollTick);

    ui->btnPlayPause->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    ui->btnPlayPause->setText("Play");
    ui->btnStop->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    ui->btnStop->setText("Stop");

    m_audioMenu = new QMenu(this);
    ui->btnAudioTracks->setMenu(m_audioMenu);
    m_audioGroup = new QActionGroup(this);

    m_subtitleMenu = new QMenu(this);
    ui->btnSubtitles->setMenu(m_subtitleMenu);
    m_subtitleGroup = new QActionGroup(this);

    connect(ui->btnOpen, &QPushButton::clicked, this, &VideoPlayerDialog::onOpenFileClicked);
    connect(ui->btnPlayPause, &QPushButton::clicked, this, &VideoPlayerDialog::onPlayPauseClicked);
    connect(ui->btnStop, &QPushButton::clicked, this, &VideoPlayerDialog::onStopClicked);
    connect(ui->btnFullscreen, &QPushButton::clicked, this, &VideoPlayerDialog::onFullscreenClicked);

    connect(ui->sliderVolume, &QSlider::valueChanged, this, [this](int val) {
        m_audioOutput->setVolume(val / 100.0f);
    });

    connect(ui->sliderTimeline, &QSlider::sliderPressed, this, [this]() {
        m_isSliderPressed = true;
    });
    connect(ui->sliderTimeline, &QSlider::sliderReleased, this, [this]() {
        m_isSliderPressed = false;
        m_player->setPosition(ui->sliderTimeline->value());
    });
    connect(ui->sliderTimeline, &QSlider::sliderMoved, this, &VideoPlayerDialog::onSliderMoved);

    connect(m_player, &QMediaPlayer::playbackStateChanged, this, &VideoPlayerDialog::onPlaybackStateChanged);
    connect(m_player, &QMediaPlayer::positionChanged, this, &VideoPlayerDialog::onPositionChanged);
    connect(m_player, &QMediaPlayer::durationChanged, this, &VideoPlayerDialog::onDurationChanged);
    connect(m_player, &QMediaPlayer::tracksChanged, this, &VideoPlayerDialog::onTracksChanged);
}

VideoPlayerDialog::~VideoPlayerDialog() {
    m_cursorPollTimer->stop();
    showCursor();
    m_player->stop();
    delete ui;
}

void VideoPlayerDialog::showCursor() {
    if (m_cursorHidden) {
        QGuiApplication::restoreOverrideCursor();
        m_cursorHidden = false;
    }
}

void VideoPlayerDialog::onCursorPollTick() {
    if (!ui->videoWidget->isFullScreen()) {
        m_cursorPollTimer->stop();
        showCursor();
        return;
    }

    QPoint currentPos = QCursor::pos();
    if (currentPos != m_lastCursorPos) {
        m_lastCursorPos = currentPos;
        m_idleTimer.restart();
        showCursor();
    } else if (!m_cursorHidden && m_idleTimer.elapsed() >= 2000) {
        QGuiApplication::setOverrideCursor(Qt::BlankCursor);
        m_cursorHidden = true;
    }
}

bool VideoPlayerDialog::eventFilter(QObject *watched, QEvent *event) {
    if (watched == ui->videoWidget || ui->videoWidget->isAncestorOf(qobject_cast<QWidget *>(watched))) {
        if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove) {
            auto *dragEvent = static_cast<QDragMoveEvent *>(event);
            if (dragEvent->mimeData()->hasUrls()) {
                dragEvent->acceptProposedAction();
                return true;
            }
        } else if (event->type() == QEvent::Drop) {
            auto *dropEvent = static_cast<QDropEvent *>(event);
            const QList<QUrl> urls = dropEvent->mimeData()->urls();
            if (!urls.isEmpty()) {
                openMedia(urls.first().toLocalFile());
                return true;
            }
        } else if (event->type() == QEvent::MouseButtonDblClick) {
            onFullscreenClicked();
            return true;
        } else if (event->type() == QEvent::KeyPress) {
            auto *keyEvent = static_cast<QKeyEvent *>(event);
            if (keyEvent->key() == Qt::Key_Escape && ui->videoWidget->isFullScreen()) {
                onFullscreenClicked();
                return true;
            }
        }
    }
    return QDialog::eventFilter(watched, event);
}

void VideoPlayerDialog::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape) {
        if (ui->videoWidget->isFullScreen()) {
            onFullscreenClicked();
        }
        event->accept();
        return;
    }
    QDialog::keyPressEvent(event);
}

void VideoPlayerDialog::dragEnterEvent(QDragEnterEvent *event) {
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void VideoPlayerDialog::dropEvent(QDropEvent *event) {
    const QList<QUrl> urls = event->mimeData()->urls();
    if (!urls.isEmpty()) {
        openMedia(urls.first().toLocalFile());
    }
}

void VideoPlayerDialog::onOpenFileClicked() {
    QString file = QFileDialog::getOpenFileName(
        this, "Videodatei öffnen", QString(),
        "Videos (*.mp4 *.mkv *.mov *.avi *.webm *.ts *.m2ts);;Alle Dateien (*.*)",
        nullptr, QFileDialog::DontUseNativeDialog);
    if (!file.isEmpty()) {
        openMedia(file);
    }
}

void VideoPlayerDialog::resizeToVideo(int videoWidth, int videoHeight) {
    if (videoWidth <= 0 || videoHeight <= 0 || isMaximized() || ui->videoWidget->isFullScreen()) {
        return;
    }

    int chromeW = qMax(0, width() - ui->videoWidget->width());
    int chromeH = qMax(0, height() - ui->videoWidget->height());
    if (chromeH < 100) chromeH = 135;

    int targetW = videoWidth + chromeW;
    int targetH = videoHeight + chromeH;

    QScreen *scr = screen() ? screen() : QGuiApplication::primaryScreen();
    if (scr) {
        QRect avail = scr->availableGeometry();
        int maxW = static_cast<int>(avail.width() * 0.90);
        int maxH = static_cast<int>(avail.height() * 0.90);

        if (targetW > maxW || targetH > maxH) {
            double scaleW = static_cast<double>(maxW - chromeW) / videoWidth;
            double scaleH = static_cast<double>(maxH - chromeH) / videoHeight;
            double scale = qMin(scaleW, scaleH);
            targetW = static_cast<int>(videoWidth * scale) + chromeW;
            targetH = static_cast<int>(videoHeight * scale) + chromeH;
        }
    }

    resize(targetW, targetH);
}

void VideoPlayerDialog::openMedia(const QString &filePath) {
    if (filePath.isEmpty()) return;

    QFileInfo info(filePath);
    setWindowTitle(QString("[▶] SFDLSauger Pro – %1").arg(info.fileName()));

    MediaProbeInfo probe = VideoTranscoder::probeMediaFile(filePath);
    if (probe.valid) {
        ui->labelStatus->setText(
            QString("Codec: %1 | Auflösung: %2×%3 | %4 fps | Datei: %5")
                .arg(probe.videoCodec)
                .arg(probe.width).arg(probe.height)
                .arg(probe.fps, 0, 'f', 2)
                .arg(info.fileName())
            );
        resizeToVideo(probe.width, probe.height);
    } else {
        ui->labelStatus->setText(info.fileName());
    }

    m_player->setSource(QUrl::fromLocalFile(filePath));
    m_player->play();
}

void VideoPlayerDialog::onFullscreenClicked() {
    bool nextFull = !ui->videoWidget->isFullScreen();
    ui->videoWidget->setFullScreen(nextFull);

    if (nextFull) {
        m_lastCursorPos = QCursor::pos();
        m_idleTimer.restart();
        m_cursorPollTimer->start();
    } else {
        m_cursorPollTimer->stop();
        showCursor();
    }
}

void VideoPlayerDialog::onPlayPauseClicked() {
    if (m_player->playbackState() == QMediaPlayer::PlayingState) {
        m_player->pause();
    } else {
        m_player->play();
    }
}

void VideoPlayerDialog::onStopClicked() {
    m_player->stop();
}

void VideoPlayerDialog::onPlaybackStateChanged(QMediaPlayer::PlaybackState state) {
    if (state == QMediaPlayer::PlayingState) {
        ui->btnPlayPause->setIcon(style()->standardIcon(QStyle::SP_MediaPause));
        ui->btnPlayPause->setText("Pause");
    } else {
        ui->btnPlayPause->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
        ui->btnPlayPause->setText("Play");
    }
}

void VideoPlayerDialog::onPositionChanged(qint64 positionMs) {
    if (!m_isSliderPressed) {
        ui->sliderTimeline->setValue(static_cast<int>(positionMs));
    }
    ui->labelCurrentTime->setText(formatDuration(positionMs));
}

void VideoPlayerDialog::onDurationChanged(qint64 durationMs) {
    ui->sliderTimeline->setRange(0, static_cast<int>(durationMs));
    ui->labelTotalTime->setText(formatDuration(durationMs));
}

void VideoPlayerDialog::onSliderMoved(int positionMs) {
    ui->labelCurrentTime->setText(formatDuration(positionMs));
}

void VideoPlayerDialog::onTracksChanged() {
    for (QAction *act : m_audioGroup->actions()) {
        m_audioGroup->removeAction(act);
    }
    m_audioMenu->clear();

    const auto audioTracks = m_player->audioTracks();
    ui->btnAudioTracks->setEnabled(!audioTracks.isEmpty());

    if (!audioTracks.isEmpty()) {
        int activeAudio = m_player->activeAudioTrack();
        for (int i = 0; i < audioTracks.size(); ++i) {
            QString lang = audioTracks[i].stringValue(QMediaMetaData::Language);
            QString title = audioTracks[i].stringValue(QMediaMetaData::Title);
            QString label = QString("Spur %1").arg(i + 1);
            if (!lang.isEmpty()) label += QString(" [%1]").arg(lang.toUpper());
            if (!title.isEmpty()) label += QString(" - %1").arg(title);

            QAction *act = m_audioMenu->addAction(label);
            act->setCheckable(true);
            act->setChecked(i == activeAudio);
            m_audioGroup->addAction(act);
            connect(act, &QAction::triggered, this, [this, i]() {
                m_player->setActiveAudioTrack(i);
            });
        }
    }

    for (QAction *act : m_subtitleGroup->actions()) {
        m_subtitleGroup->removeAction(act);
    }
    m_subtitleMenu->clear();

    const auto subTracks = m_player->subtitleTracks();
    ui->btnSubtitles->setEnabled(!subTracks.isEmpty());

    if (!subTracks.isEmpty()) {
        int activeSub = m_player->activeSubtitleTrack();

        QAction *offAct = m_subtitleMenu->addAction("Deaktiviert");
        offAct->setCheckable(true);
        offAct->setChecked(activeSub < 0);
        m_subtitleGroup->addAction(offAct);
        connect(offAct, &QAction::triggered, this, [this]() {
            m_player->setActiveSubtitleTrack(-1);
        });
        m_subtitleMenu->addSeparator();

        for (int i = 0; i < subTracks.size(); ++i) {
            QString lang = subTracks[i].stringValue(QMediaMetaData::Language);
            QString title = subTracks[i].stringValue(QMediaMetaData::Title);
            QString label = QString("Untertitel %1").arg(i + 1);
            if (!lang.isEmpty()) label += QString(" [%1]").arg(lang.toUpper());
            if (!title.isEmpty()) label += QString(" - %1").arg(title);

            QAction *act = m_subtitleMenu->addAction(label);
            act->setCheckable(true);
            act->setChecked(i == activeSub);
            m_subtitleGroup->addAction(act);
            connect(act, &QAction::triggered, this, [this, i]() {
                m_player->setActiveSubtitleTrack(i);
            });
        }
    }
}

QString VideoPlayerDialog::formatDuration(qint64 ms) {
    if (ms < 0) ms = 0;
    qint64 totalSecs = ms / 1000;
    qint64 h = totalSecs / 3600;
    qint64 m = (totalSecs % 3600) / 60;
    qint64 s = totalSecs % 60;
    return QString("%1:%2:%3")
        .arg(h, 2, 10, QChar('0'))
        .arg(m, 2, 10, QChar('0'))
        .arg(s, 2, 10, QChar('0'));
}
