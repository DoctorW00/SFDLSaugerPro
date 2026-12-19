#pragma once

#include <QDialog>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QThread>
#include "videotranscoder.h"

namespace Ui {
class TranscodeDialog;
}

class TranscodeDialog : public QDialog {
    Q_OBJECT

public:
    explicit TranscodeDialog(QWidget *parent = nullptr);
    ~TranscodeDialog() override;

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    void onBrowseInput();
    void onBrowseOutput();
    void onPreviewClicked();
    void onInputFileChanged();
    void onStartOrCancelClicked();
    void onPauseClicked();
    void updateUiState();

private:
    Ui::TranscodeDialog *ui;
    bool m_userEditedOutput = false;
    bool m_isRunning = false;
    QString m_lastFinishedOutputPath;
    VideoTranscoder *m_activeWorker = nullptr;

    void populateEncoders();
    void populateResolutions();
    void setRunningState(bool running);
    VideoCodecType getSelectedCodec() const;
    QString getSelectedEncoderName() const;
};
