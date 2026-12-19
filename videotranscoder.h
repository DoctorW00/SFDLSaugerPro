#pragma once

#include <QObject>
#include <QString>
#include <QList>
#include <QSet>
#include <QMutex>
#include <QWaitCondition>
#include <atomic>

enum class VideoCodecType {
    AVC_H264,
    HEVC_H265,
    AV1,
    VVC_H266
};

struct EncoderVariant {
    QString displayName;
    QString ffmpegName;
    bool isHardware;
};

enum class QualityWarningLevel {
    Normal,
    TooLowPixelated,
    TooHighHugeFile
};

struct QualityEvaluation {
    int rawValue;
    QualityWarningLevel warning;
    QString warningText;
};

struct StreamTrackInfo {
    int streamIndex;       // Echter FFmpeg Stream-Index in der Quelldatei
    bool isAudio;          // true = Tonspur, false = Untertitel
    QString description;   // z.B. "Ton #1: deu (ac3, 6 Kanäle)"
};

struct MediaProbeInfo {
    bool valid = false;
    int width = 0;
    int height = 0;
    double fps = 0.0;
    QString videoCodec;
    QString durationText;
    QList<StreamTrackInfo> tracks; // Alle Ton- und Untertitelspuren
};

struct TranscodeJob {
    QString inputPath;
    QString outputPath;
    QString encoderName;
    int qualityValue = 20;
    int targetWidth = 0;           // 0 = Originalauflösung behalten, sonst z.B. 1920, 1280...
    QSet<int> enabledStreamIndices; // Nur diese Audio-/Untertitel-Streams kopieren
};

class VideoTranscoder : public QObject {
    Q_OBJECT
public:
    explicit VideoTranscoder(QObject *parent = nullptr);

    static QList<EncoderVariant> getAvailableVariants(VideoCodecType codec);
    static QualityEvaluation evaluateQuality(VideoCodecType codec, int percent);
    static QString generateDefaultOutputPath(const QString &inputPath, const QString &ffmpegEncoderName);
    static QString normalizeOutputExtension(const QString &outputPath, const QString &inputPath = QString());
    static MediaProbeInfo probeMediaFile(const QString &inputPath);

    void requestCancel();
    void setPaused(bool paused);
    bool isPaused() const;

public slots:
    void transcode(const TranscodeJob &job);

signals:
    void progressChanged(int percent);
    void finished(bool success, const QString &message);

private:
    std::atomic<bool> m_cancelRequested{false};
    std::atomic<bool> m_paused{false};
    QMutex m_pauseMutex;
    QWaitCondition m_pauseCondition;
};

