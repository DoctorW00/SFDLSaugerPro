#include "transcodedialog.h"
#include "ui_transcodedialog.h"
#include "videoplayerdialog.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QMimeData>
#include <QMessageBox>
#include <QStyle>
#include <QListWidgetItem>

TranscodeDialog::TranscodeDialog(QWidget *parent)
    : QDialog(parent), ui(new Ui::TranscodeDialog) {
    ui->setupUi(this);
    setAcceptDrops(true);
    ui->btnPause->hide();
    ui->btnPreview->setEnabled(false);

    populateEncoders();
    populateResolutions();

    connect(ui->btnBrowseInput, &QPushButton::clicked, this, &TranscodeDialog::onBrowseInput);
    connect(ui->btnBrowseOutput, &QPushButton::clicked, this, &TranscodeDialog::onBrowseOutput);
    connect(ui->btnPreview, &QPushButton::clicked, this, &TranscodeDialog::onPreviewClicked);
    connect(ui->lineEditInput, &QLineEdit::textChanged, this, &TranscodeDialog::onInputFileChanged);

    connect(ui->lineEditOutput, &QLineEdit::textEdited, this, [this]() {
        m_userEditedOutput = true;
    });
    connect(ui->lineEditOutput, &QLineEdit::textChanged, this, [this](const QString &text) {
        bool ready = (!m_lastFinishedOutputPath.isEmpty() && text == m_lastFinishedOutputPath && QFileInfo::exists(text));
        ui->btnPreview->setEnabled(ready);
    });
    connect(ui->lineEditOutput, &QLineEdit::editingFinished, this, [this]() {
        QString fixed = VideoTranscoder::normalizeOutputExtension(
            ui->lineEditOutput->text(), ui->lineEditInput->text());
        if (!fixed.isEmpty()) ui->lineEditOutput->setText(fixed);
    });

    connect(ui->sliderQuality, &QSlider::valueChanged, this, &TranscodeDialog::updateUiState);
    connect(ui->comboAvcEncoder, &QComboBox::currentIndexChanged, this, &TranscodeDialog::updateUiState);
    connect(ui->comboHevcEncoder, &QComboBox::currentIndexChanged, this, &TranscodeDialog::updateUiState);
    connect(ui->comboAv1Encoder, &QComboBox::currentIndexChanged, this, &TranscodeDialog::updateUiState);
    connect(ui->comboVvcEncoder, &QComboBox::currentIndexChanged, this, &TranscodeDialog::updateUiState);

    auto bindBoxHighlight = [this](QCheckBox *cb, QFrame *box) {
        connect(cb, &QCheckBox::toggled, this, [this, box](bool checked) {
            box->setProperty("selected", checked);
            box->style()->unpolish(box);
            box->style()->polish(box);
            updateUiState();
        });
    };
    bindBoxHighlight(ui->checkAvc,  ui->boxAvc);
    bindBoxHighlight(ui->checkHevc, ui->boxHevc);
    bindBoxHighlight(ui->checkAv1,  ui->boxAv1);
    bindBoxHighlight(ui->checkVvc,  ui->boxVvc);

    connect(ui->btnStart, &QPushButton::clicked, this, &TranscodeDialog::onStartOrCancelClicked);
    connect(ui->btnPause, &QPushButton::clicked, this, &TranscodeDialog::onPauseClicked);

    updateUiState();
}

TranscodeDialog::~TranscodeDialog() {
    if (m_activeWorker) {
        m_activeWorker->requestCancel();
    }
    delete ui;
}

void TranscodeDialog::populateEncoders() {
    auto fillCombo = [](QComboBox *combo, QFrame *box, VideoCodecType type) {
        const auto variants = VideoTranscoder::getAvailableVariants(type);
        for (const auto &v : variants) {
            combo->addItem(v.displayName, v.ffmpegName);
        }
        box->setEnabled(!variants.isEmpty());
    };

    fillCombo(ui->comboAvcEncoder,  ui->boxAvc,  VideoCodecType::AVC_H264);
    fillCombo(ui->comboHevcEncoder, ui->boxHevc, VideoCodecType::HEVC_H265);
    fillCombo(ui->comboAv1Encoder,  ui->boxAv1,  VideoCodecType::AV1);
    fillCombo(ui->comboVvcEncoder,  ui->boxVvc,  VideoCodecType::VVC_H266);
}

void TranscodeDialog::populateResolutions() {
    ui->comboResolution->addItem("Original-Auflösung behalten", 0);
    ui->comboResolution->addItem("4K / UHD (2160p - Breite 3840)", 3840);
    ui->comboResolution->addItem("WQHD (1440p - Breite 2560)", 2560);
    ui->comboResolution->addItem("Full HD (1080p - Breite 1920)", 1920);
    ui->comboResolution->addItem("HD Ready (720p - Breite 1280)", 1280);
    ui->comboResolution->addItem("SD (480p - Breite 854)", 854);
}

void TranscodeDialog::dragEnterEvent(QDragEnterEvent *event) {
    if (!m_isRunning && event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void TranscodeDialog::dropEvent(QDropEvent *event) {
    if (m_isRunning) return;
    const QList<QUrl> urls = event->mimeData()->urls();
    if (!urls.isEmpty()) {
        m_userEditedOutput = false;
        ui->lineEditInput->setText(urls.first().toLocalFile());
    }
}

void TranscodeDialog::onBrowseInput() {
    QString file = QFileDialog::getOpenFileName(
        this, "Videodatei auswählen", QString(),
        "Videos (*.mp4 *.mkv *.mov *.avi *.webm *.ts *.m2ts);;Alle Dateien (*.*)",
        nullptr, QFileDialog::DontUseNativeDialog);
    if (!file.isEmpty()) {
        m_userEditedOutput = false;
        ui->lineEditInput->setText(file);
    }
}

void TranscodeDialog::onBrowseOutput() {
    QString file = QFileDialog::getSaveFileName(
        this, "Zieldatei festlegen", ui->lineEditOutput->text(),
        "MP4 Video (*.mp4);;Matroska Video (*.mkv)",
        nullptr, QFileDialog::DontUseNativeDialog);
    if (!file.isEmpty()) {
        m_userEditedOutput = true;
        ui->lineEditOutput->setText(
            VideoTranscoder::normalizeOutputExtension(file, ui->lineEditInput->text()));
    }
}

void TranscodeDialog::onPreviewClicked() {
    if (m_lastFinishedOutputPath.isEmpty() || !QFileInfo::exists(m_lastFinishedOutputPath)) {
        ui->btnPreview->setEnabled(false);
        QMessageBox::warning(this, "Vorschau nicht möglich", "Die transcodierte Datei ist noch nicht fertig oder wurde nicht gefunden.");
        return;
    }

    VideoPlayerDialog player(this);
    player.openMedia(m_lastFinishedOutputPath);
    player.exec();
}

void TranscodeDialog::onInputFileChanged() {
    QString inputPath = ui->lineEditInput->text().trimmed();
    ui->listWidgetTracks->clear();
    ui->listWidgetTracks->hide();

    if (inputPath.isEmpty()) {
        ui->labelMediaInfo->setText("Keine Datei geladen.");
        updateUiState();
        return;
    }

    MediaProbeInfo info = VideoTranscoder::probeMediaFile(inputPath);
    if (!info.valid) {
        ui->labelMediaInfo->setText("Datei konnte nicht als Video erkannt werden.");
        updateUiState();
        return;
    }

    ui->labelMediaInfo->setText(
        QString("Quelle: %1×%2 | %3 fps | %4 | Dauer: %5")
            .arg(info.width).arg(info.height)
            .arg(info.fps, 0, 'f', 2)
            .arg(info.videoCodec, info.durationText)
        );

    for (const auto &track : info.tracks) {
        QListWidgetItem *item = new QListWidgetItem(track.description, ui->listWidgetTracks);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Checked);
        item->setData(Qt::UserRole, track.streamIndex);
    }

    ui->listWidgetTracks->setVisible(!info.tracks.isEmpty());
    updateUiState();
}

VideoCodecType TranscodeDialog::getSelectedCodec() const {
    if (ui->checkAvc->isChecked()) return VideoCodecType::AVC_H264;
    if (ui->checkAv1->isChecked()) return VideoCodecType::AV1;
    if (ui->checkVvc->isChecked()) return VideoCodecType::VVC_H266;
    return VideoCodecType::HEVC_H265;
}

QString TranscodeDialog::getSelectedEncoderName() const {
    if (ui->checkAvc->isChecked()) return ui->comboAvcEncoder->currentData().toString();
    if (ui->checkAv1->isChecked()) return ui->comboAv1Encoder->currentData().toString();
    if (ui->checkVvc->isChecked()) return ui->comboVvcEncoder->currentData().toString();
    return ui->comboHevcEncoder->currentData().toString();
}

void TranscodeDialog::updateUiState() {
    int percent = ui->sliderQuality->value();
    ui->labelQualityPercent->setText(QString("%1 %").arg(percent));

    auto evalAvc  = VideoTranscoder::evaluateQuality(VideoCodecType::AVC_H264, percent);
    auto evalHevc = VideoTranscoder::evaluateQuality(VideoCodecType::HEVC_H265, percent);
    auto evalAv1  = VideoTranscoder::evaluateQuality(VideoCodecType::AV1, percent);
    auto evalVvc  = VideoTranscoder::evaluateQuality(VideoCodecType::VVC_H266, percent);

    ui->labelAvcValue->setText(QString("CRF: %1").arg(evalAvc.rawValue));
    ui->labelHevcValue->setText(QString("CRF: %1").arg(evalHevc.rawValue));
    ui->labelAv1Value->setText(QString("CRF: %1").arg(evalAv1.rawValue));
    ui->labelVvcValue->setText(QString("QP: %1").arg(evalVvc.rawValue));

    auto activeEval = VideoTranscoder::evaluateQuality(getSelectedCodec(), percent);
    if (activeEval.warning == QualityWarningLevel::Normal) {
        ui->labelQualityWarning->clear();
        ui->labelQualityWarning->hide();
    } else {
        ui->labelQualityWarning->setText(activeEval.warningText);
        ui->labelQualityWarning->setStyleSheet(
            activeEval.warning == QualityWarningLevel::TooLowPixelated
                ? "color: #ff5555;"
                : "color: #f1c40f;"
            );
        ui->labelQualityWarning->show();
    }

    QString inputPath = ui->lineEditInput->text().trimmed();
    if (!inputPath.isEmpty() && !m_userEditedOutput) {
        ui->lineEditOutput->setText(
            VideoTranscoder::generateDefaultOutputPath(inputPath, getSelectedEncoderName())
            );
    }
}

void TranscodeDialog::setRunningState(bool running) {
    m_isRunning = running;
    ui->groupFiles->setEnabled(!running);
    ui->groupQuality->setEnabled(!running);
    ui->groupAdvanced->setEnabled(!running);
    ui->groupCodecs->setEnabled(!running);
    ui->btnCancel->setEnabled(!running);

    if (running) {
        ui->btnStart->setText("Abbrechen");
        ui->btnPause->setText("Pause");
        ui->btnPause->show();
    } else {
        ui->btnStart->setText("Transcodieren starten");
        ui->btnPause->hide();
    }
}

void TranscodeDialog::onPauseClicked() {
    if (!m_activeWorker) return;
    bool nextPauseState = !m_activeWorker->isPaused();
    m_activeWorker->setPaused(nextPauseState);
    ui->btnPause->setText(nextPauseState ? "Fortsetzen" : "Pause");
}

void TranscodeDialog::onStartOrCancelClicked() {
    if (m_isRunning) {
        if (m_activeWorker) {
            ui->btnStart->setEnabled(false);
            ui->btnStart->setText("Breche ab...");
            m_activeWorker->requestCancel();
        }
        return;
    }

    QString input = ui->lineEditInput->text().trimmed();
    QString output = VideoTranscoder::normalizeOutputExtension(ui->lineEditOutput->text(), input);
    ui->lineEditOutput->setText(output);

    if (input.isEmpty() || output.isEmpty()) {
        QMessageBox::warning(this, "Fehlende Angaben", "Bitte wähle zuerst eine Quell- und Zieldatei aus.");
        return;
    }

    m_lastFinishedOutputPath.clear();
    ui->btnPreview->setEnabled(false);

    TranscodeJob job;
    job.inputPath = input;
    job.outputPath = output;
    job.encoderName = getSelectedEncoderName();
    job.qualityValue = VideoTranscoder::evaluateQuality(getSelectedCodec(), ui->sliderQuality->value()).rawValue;
    job.targetWidth = ui->comboResolution->currentData().toInt();

    for (int i = 0; i < ui->listWidgetTracks->count(); ++i) {
        QListWidgetItem *item = ui->listWidgetTracks->item(i);
        if (item->checkState() == Qt::Checked) {
            job.enabledStreamIndices.insert(item->data(Qt::UserRole).toInt());
        }
    }

    ui->progressBar->setValue(0);
    setRunningState(true);

    QThread *thread = new QThread(this);
    m_activeWorker = new VideoTranscoder();
    m_activeWorker->moveToThread(thread);

    connect(thread, &QThread::started, m_activeWorker, [worker = m_activeWorker, job]() {
        worker->transcode(job);
    });
    connect(m_activeWorker, &VideoTranscoder::progressChanged, ui->progressBar, &QProgressBar::setValue);
    connect(m_activeWorker, &VideoTranscoder::finished, this, [this, thread, output](bool success, const QString &msg) {
        m_activeWorker = nullptr;
        ui->btnStart->setEnabled(true);
        setRunningState(false);
        thread->quit();

        if (success && QFileInfo::exists(output)) {
            m_lastFinishedOutputPath = output;
            ui->btnPreview->setEnabled(true);
            QMessageBox::information(this, "Fertig", msg);
        } else {
            m_lastFinishedOutputPath.clear();
            ui->btnPreview->setEnabled(false);
            QMessageBox::warning(this, "Hinweis", msg);
        }
    });
    connect(thread, &QThread::finished, m_activeWorker, &QObject::deleteLater);
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);

    thread->start();
}
