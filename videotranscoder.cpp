#include "videotranscoder.h"
#include <QFile>
#include <QFileInfo>
#include <cmath>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/opt.h>
#include <libavutil/imgutils.h>
#include <libavutil/dict.h>
#include <libswscale/swscale.h>
}

VideoTranscoder::VideoTranscoder(QObject *parent) : QObject(parent) {
    av_log_set_callback([](void *, int, const char *, va_list) {});
}

static bool testEncoderWorks(const QString &encoderName) {
    av_log_set_callback([](void *, int, const char *, va_list) {});
    const AVCodec *codec = avcodec_find_encoder_by_name(encoderName.toUtf8().constData());
    if (!codec) return false;

    qputenv("SVT_LOG", "1");
    AVCodecContext *ctx = avcodec_alloc_context3(codec);
    if (!ctx) return false;

    ctx->width = 256;
    ctx->height = 256;
    ctx->time_base = AVRational{1, 30};
    ctx->framerate = AVRational{30, 1};
    ctx->pix_fmt = AV_PIX_FMT_YUV420P;
    ctx->bit_rate = 1000000;

    bool available = (avcodec_open2(ctx, codec, nullptr) >= 0);
    avcodec_free_context(&ctx);
    return available;
}

QList<EncoderVariant> VideoTranscoder::getAvailableVariants(VideoCodecType codec) {
    QList<EncoderVariant> candidates;
    switch (codec) {
    case VideoCodecType::AVC_H264:
        candidates = {
            {"CPU / Software (libx264)", "libx264", false},
            {"NVIDIA GPU (h264_nvenc)", "h264_nvenc", true},
            {"AMD GPU (h264_amf)", "h264_amf", true},
            {"Intel QuickSync (h264_qsv)", "h264_qsv", true}
        };
        break;
    case VideoCodecType::HEVC_H265:
        candidates = {
            {"CPU / Software (libx265)", "libx265", false},
            {"NVIDIA GPU (hevc_nvenc)", "hevc_nvenc", true},
            {"AMD GPU (hevc_amf)", "hevc_amf", true},
            {"Intel QuickSync (hevc_qsv)", "hevc_qsv", true}
        };
        break;
    case VideoCodecType::AV1:
        candidates = {
            {"CPU / Software (libsvtav1)", "libsvtav1", false},
            {"NVIDIA GPU (av1_nvenc)", "av1_nvenc", true},
            {"AMD GPU (av1_amf)", "av1_amf", true},
            {"Intel QuickSync (av1_qsv)", "av1_qsv", true}
        };
        break;
    case VideoCodecType::VVC_H266:
        candidates = {
            {"CPU / Software (libvvenc)", "libvvenc", false}
        };
        break;
    }

    QList<EncoderVariant> available;
    for (const auto &variant : candidates) {
        if (!variant.isHardware) {
            if (avcodec_find_encoder_by_name(variant.ffmpegName.toUtf8().constData()) != nullptr) {
                available.append(variant);
            }
        } else if (testEncoderWorks(variant.ffmpegName)) {
            available.append(variant);
        }
    }
    return available;
}

QualityEvaluation VideoTranscoder::evaluateQuality(VideoCodecType codec, int percent) {
    percent = qBound(0, percent, 100);
    double ratio = percent / 100.0;
    int maxScale = (codec == VideoCodecType::AV1 || codec == VideoCodecType::VVC_H266) ? 63 : 51;
    int rawVal = static_cast<int>(std::round(maxScale * (1.0 - ratio)));

    QualityEvaluation result;
    result.rawValue = rawVal;
    result.warning = QualityWarningLevel::Normal;

    if (codec == VideoCodecType::AVC_H264 || codec == VideoCodecType::HEVC_H265) {
        if (rawVal > 33) {
            result.warning = QualityWarningLevel::TooLowPixelated;
            result.warningText = QString("⚠️ Achtung (CRF %1): Sehr starke Artefakte / Pixelbrei zu erwarten!").arg(rawVal);
        } else if (rawVal < 15) {
            result.warning = QualityWarningLevel::TooHighHugeFile;
            result.warningText = QString("⚠️ Hinweis (CRF %1): Kaum sichtbarer Vorteil, aber extrem große Datei!").arg(rawVal);
        }
    } else {
        if (rawVal > 47) {
            result.warning = QualityWarningLevel::TooLowPixelated;
            result.warningText = QString("⚠️ Achtung (CRF %1): Sehr starke Artefakte / Pixelbrei zu erwarten!").arg(rawVal);
        } else if (rawVal < 16) {
            result.warning = QualityWarningLevel::TooHighHugeFile;
            result.warningText = QString("⚠️ Hinweis (CRF %1): Kaum sichtbarer Vorteil, aber extrem große Datei!").arg(rawVal);
        }
    }
    return result;
}

QString VideoTranscoder::normalizeOutputExtension(const QString &outputPath, const QString &inputPath) {
    QString trimmed = outputPath.trimmed();
    if (trimmed.isEmpty()) return QString();

    QFileInfo outInfo(trimmed);
    QString ext = outInfo.suffix().toLower();
    if (ext == "mp4" || ext == "mkv") {
        return trimmed;
    }

    QFileInfo inInfo(inputPath);
    QString fallbackExt = (inInfo.suffix().compare("mkv", Qt::CaseInsensitive) == 0) ? "mkv" : "mp4";
    return outInfo.absolutePath() + "/" + outInfo.completeBaseName() + "." + fallbackExt;
}

QString VideoTranscoder::generateDefaultOutputPath(const QString &inputPath, const QString &ffmpegEncoderName) {
    QFileInfo info(inputPath);
    if (inputPath.isEmpty()) return QString();

    QString targetExt = (info.suffix().compare("mkv", Qt::CaseInsensitive) == 0) ? "mkv" : "mp4";
    return info.absolutePath() + "/" + info.completeBaseName() + "-" + ffmpegEncoderName + "_encoded." + targetExt;
}

MediaProbeInfo VideoTranscoder::probeMediaFile(const QString &inputPath) {
    MediaProbeInfo info;
    AVFormatContext *fmtCtx = nullptr;
    if (avformat_open_input(&fmtCtx, inputPath.toUtf8().constData(), nullptr, nullptr) < 0) {
        return info;
    }
    if (avformat_find_stream_info(fmtCtx, nullptr) < 0) {
        avformat_close_input(&fmtCtx);
        return info;
    }

    if (fmtCtx->duration > 0) {
        int64_t secs = fmtCtx->duration / AV_TIME_BASE;
        info.durationText = QString("%1:%2:%3")
                                .arg(secs / 3600, 2, 10, QChar('0'))
                                .arg((secs % 3600) / 60, 2, 10, QChar('0'))
                                .arg(secs % 60, 2, 10, QChar('0'));
    } else {
        info.durationText = "Unbekannt";
    }

    int audioCount = 0;
    int subCount = 0;

    for (unsigned int i = 0; i < fmtCtx->nb_streams; ++i) {
        AVStream *st = fmtCtx->streams[i];
        AVCodecParameters *par = st->codecpar;
        const char *codecName = avcodec_get_name(par->codec_id);

        if (par->codec_type == AVMEDIA_TYPE_VIDEO && !info.valid) {
            info.valid = true;
            info.width = par->width;
            info.height = par->height;
            info.videoCodec = QString::fromLatin1(codecName).toUpper();
            AVRational fr = av_guess_frame_rate(fmtCtx, st, nullptr);
            info.fps = (fr.den > 0) ? av_q2d(fr) : 0.0;
        } else if (par->codec_type == AVMEDIA_TYPE_AUDIO) {
            audioCount++;
            AVDictionaryEntry *lang = av_dict_get(st->metadata, "language", nullptr, 0);
            AVDictionaryEntry *title = av_dict_get(st->metadata, "title", nullptr, 0);
            QString langStr = lang ? QString::fromUtf8(lang->value).toUpper() : "UND";
            QString titleStr = title ? QString(" - \"%1\"").arg(QString::fromUtf8(title->value)) : "";

            StreamTrackInfo track;
            track.streamIndex = static_cast<int>(i);
            track.isAudio = true;
            track.description = QString("🔊 Ton #%1: [%2] %3 (%4 Ch)%5")
                                    .arg(audioCount).arg(langStr, QString::fromLatin1(codecName).toUpper())
                                    .arg(par->ch_layout.nb_channels).arg(titleStr);
            info.tracks.append(track);
        } else if (par->codec_type == AVMEDIA_TYPE_SUBTITLE) {
            subCount++;
            AVDictionaryEntry *lang = av_dict_get(st->metadata, "language", nullptr, 0);
            AVDictionaryEntry *title = av_dict_get(st->metadata, "title", nullptr, 0);
            QString langStr = lang ? QString::fromUtf8(lang->value).toUpper() : "UND";
            QString titleStr = title ? QString(" - \"%1\"").arg(QString::fromUtf8(title->value)) : "";

            StreamTrackInfo track;
            track.streamIndex = static_cast<int>(i);
            track.isAudio = false;
            track.description = QString("💬 Untertitel #%1: [%2] %3%4")
                                    .arg(subCount).arg(langStr, QString::fromLatin1(codecName).toUpper(), titleStr);
            info.tracks.append(track);
        }
    }

    avformat_close_input(&fmtCtx);
    return info;
}

void VideoTranscoder::requestCancel() {
    m_cancelRequested = true;
    setPaused(false);
}

void VideoTranscoder::setPaused(bool paused) {
    QMutexLocker locker(&m_pauseMutex);
    m_paused = paused;
    if (!m_paused) {
        m_pauseCondition.wakeAll();
    }
}

bool VideoTranscoder::isPaused() const {
    return m_paused;
}

void VideoTranscoder::transcode(const TranscodeJob &job) {
    m_cancelRequested = false;
    m_paused = false;
    qputenv("SVT_LOG", "1");

    QString finalOutputPath = normalizeOutputExtension(job.outputPath, job.inputPath);
    bool isMkvOutput = finalOutputPath.endsWith(".mkv", Qt::CaseInsensitive);

    AVFormatContext *inFmtCtx = nullptr;
    AVFormatContext *outFmtCtx = nullptr;
    AVCodecContext *decCtx = nullptr;
    AVCodecContext *encCtx = nullptr;
    SwsContext *swsCtx = nullptr;
    AVPacket *pkt = av_packet_alloc();
    AVFrame *decFrame = av_frame_alloc();
    AVFrame *encFrame = av_frame_alloc();

    auto cleanup = [&]() {
        if (swsCtx) sws_freeContext(swsCtx);
        if (encFrame) av_frame_free(&encFrame);
        if (decFrame) av_frame_free(&decFrame);
        if (pkt) av_packet_free(&pkt);
        if (encCtx) avcodec_free_context(&encCtx);
        if (decCtx) avcodec_free_context(&decCtx);
        if (outFmtCtx) {
            if (!(outFmtCtx->oformat->flags & AVFMT_NOFILE) && outFmtCtx->pb) {
                avio_closep(&outFmtCtx->pb);
            }
            avformat_free_context(outFmtCtx);
        }
        if (inFmtCtx) avformat_close_input(&inFmtCtx);
    };

    if (avformat_open_input(&inFmtCtx, job.inputPath.toUtf8().constData(), nullptr, nullptr) < 0 ||
        avformat_find_stream_info(inFmtCtx, nullptr) < 0) {
        cleanup();
        emit finished(false, "Quelldatei konnte nicht geöffnet werden.");
        return;
    }

    int videoStreamIdx = av_find_best_stream(inFmtCtx, AVMEDIA_TYPE_VIDEO, -1, -1, nullptr, 0);
    if (videoStreamIdx < 0) {
        cleanup();
        emit finished(false, "Kein Videostream in der Datei gefunden.");
        return;
    }

    AVStream *inVideoStream = inFmtCtx->streams[videoStreamIdx];
    const AVCodec *decoder = avcodec_find_decoder(inVideoStream->codecpar->codec_id);
    decCtx = avcodec_alloc_context3(decoder);
    avcodec_parameters_to_context(decCtx, inVideoStream->codecpar);
    if (avcodec_open2(decCtx, decoder, nullptr) < 0) {
        cleanup();
        emit finished(false, "Video-Decoder konnte nicht geöffnet werden.");
        return;
    }

    avformat_alloc_output_context2(&outFmtCtx, nullptr, nullptr, finalOutputPath.toUtf8().constData());
    if (!outFmtCtx) {
        cleanup();
        emit finished(false, "Ausgabeformat konnte nicht erstellt werden.");
        return;
    }

    const AVCodec *encoder = avcodec_find_encoder_by_name(job.encoderName.toUtf8().constData());
    if (!encoder) {
        cleanup();
        emit finished(false, QString("Encoder '%1' nicht verfügbar.").arg(job.encoderName));
        return;
    }

    int outW = decCtx->width;
    int outH = decCtx->height;
    if (job.targetWidth > 0 && job.targetWidth < decCtx->width) {
        outW = job.targetWidth;
        outH = static_cast<int>(std::round((static_cast<double>(decCtx->height) / decCtx->width) * outW));
        outW = (outW + 1) & ~1;
        outH = (outH + 1) & ~1;
    }

    encCtx = avcodec_alloc_context3(encoder);
    encCtx->width = outW;
    encCtx->height = outH;
    encCtx->sample_aspect_ratio = decCtx->sample_aspect_ratio;
    encCtx->pix_fmt = AV_PIX_FMT_YUV420P;

    const enum AVPixelFormat *supportedFmts = nullptr;
    int numFmts = 0;
    if (avcodec_get_supported_config(encCtx, encoder, AV_CODEC_CONFIG_PIX_FORMAT, 0,
                                     reinterpret_cast<const void **>(&supportedFmts), &numFmts) >= 0 && supportedFmts) {
        bool supports8Bit = false;
        for (int i = 0; i < numFmts; ++i) {
            if (supportedFmts[i] == AV_PIX_FMT_YUV420P) { supports8Bit = true; break; }
        }
        if (!supports8Bit && numFmts > 0) encCtx->pix_fmt = supportedFmts[0];
    }

    encCtx->time_base = av_inv_q(av_guess_frame_rate(inFmtCtx, inVideoStream, nullptr));
    if (encCtx->time_base.num <= 0 || encCtx->time_base.den <= 0) {
        encCtx->time_base = AVRational{1, 30};
    }

    if (outFmtCtx->oformat->flags & AVFMT_GLOBALHEADER) {
        encCtx->flags |= AV_CODEC_FLAG_GLOBAL_HEADER;
    }

    AVDictionary *opts = nullptr;
    QByteArray qValStr = QByteArray::number(job.qualityValue);

    if (job.encoderName.endsWith("_nvenc")) {
        av_dict_set(&opts, "rc", "vbr", 0);
        av_dict_set(&opts, "cq", qValStr.constData(), 0);
        av_dict_set(&opts, "preset", "p4", 0);
    } else if (job.encoderName.endsWith("_amf")) {
        av_dict_set(&opts, "rc", "cqp", 0);
        av_dict_set(&opts, "qp_i", qValStr.constData(), 0);
        av_dict_set(&opts, "qp_p", qValStr.constData(), 0);
    } else if (job.encoderName.endsWith("_qsv")) {
        av_dict_set(&opts, "global_quality", qValStr.constData(), 0);
    } else if (job.encoderName == "libvvenc") {
        encCtx->bit_rate = 0;
        av_dict_set(&opts, "preset", "faster", 0);
        av_dict_set(&opts, "qp", qValStr.constData(), 0);
    } else {
        av_dict_set(&opts, "crf", qValStr.constData(), 0);
    }

    int openRet = avcodec_open2(encCtx, encoder, &opts);
    if (openRet < 0) {
        char errBuf[AV_ERROR_MAX_STRING_SIZE] = {0};
        av_strerror(openRet, errBuf, sizeof(errBuf));
        av_dict_free(&opts);
        cleanup();
        emit finished(false, QString("Encoder '%1' Fehler: %2").arg(job.encoderName, QString::fromUtf8(errBuf)));
        return;
    }
    av_dict_free(&opts);

    QList<int> streamMapping(inFmtCtx->nb_streams, -1);
    int outStreamIdx = 0;

    for (unsigned int i = 0; i < inFmtCtx->nb_streams; i++) {
        AVStream *inStream = inFmtCtx->streams[i];
        int idx = static_cast<int>(i);
        if (idx == videoStreamIdx) {
            AVStream *outStream = avformat_new_stream(outFmtCtx, nullptr);
            avcodec_parameters_from_context(outStream->codecpar, encCtx);
            outStream->time_base = encCtx->time_base;
            streamMapping[i] = outStreamIdx++;
        } else if (inStream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO &&
                   job.enabledStreamIndices.contains(idx)) {
            AVStream *outStream = avformat_new_stream(outFmtCtx, nullptr);
            avcodec_parameters_copy(outStream->codecpar, inStream->codecpar);
            outStream->codecpar->codec_tag = 0;
            av_dict_copy(&outStream->metadata, inStream->metadata, 0);
            streamMapping[i] = outStreamIdx++;
        } else if (inStream->codecpar->codec_type == AVMEDIA_TYPE_SUBTITLE &&
                   job.enabledStreamIndices.contains(idx)) {
            bool isTextSub = (inStream->codecpar->codec_id == AV_CODEC_ID_MOV_TEXT ||
                              inStream->codecpar->codec_id == AV_CODEC_ID_SUBRIP ||
                              inStream->codecpar->codec_id == AV_CODEC_ID_ASS);
            if (isMkvOutput || isTextSub) {
                AVStream *outStream = avformat_new_stream(outFmtCtx, nullptr);
                avcodec_parameters_copy(outStream->codecpar, inStream->codecpar);
                if (!isMkvOutput) outStream->codecpar->codec_id = AV_CODEC_ID_MOV_TEXT;
                outStream->codecpar->codec_tag = 0;
                av_dict_copy(&outStream->metadata, inStream->metadata, 0);
                streamMapping[i] = outStreamIdx++;
            }
        }
    }

    if (!(outFmtCtx->oformat->flags & AVFMT_NOFILE)) {
        if (avio_open(&outFmtCtx->pb, finalOutputPath.toUtf8().constData(), AVIO_FLAG_WRITE) < 0) {
            cleanup();
            emit finished(false, "Zieldatei konnte nicht zum Schreiben geöffnet werden.");
            return;
        }
    }

    if (avformat_write_header(outFmtCtx, nullptr) < 0) {
        cleanup();
        emit finished(false, "Fehler beim Schreiben des Datei-Headers.");
        return;
    }

    swsCtx = sws_getContext(decCtx->width, decCtx->height, decCtx->pix_fmt,
                            encCtx->width, encCtx->height, encCtx->pix_fmt,
                            SWS_LANCZOS, nullptr, nullptr, nullptr);
    encFrame->format = encCtx->pix_fmt;
    encFrame->width = encCtx->width;
    encFrame->height = encCtx->height;
    av_frame_get_buffer(encFrame, 0);

    int64_t totalDuration = inFmtCtx->duration;
    int64_t frameCounter = 0;

    auto encodeAndWrite = [&](AVFrame *frame) {
        if (avcodec_send_frame(encCtx, frame) < 0) return;
        AVPacket *encPkt = av_packet_alloc();
        while (avcodec_receive_packet(encCtx, encPkt) >= 0) {
            encPkt->stream_index = streamMapping[videoStreamIdx];
            av_packet_rescale_ts(encPkt, encCtx->time_base, outFmtCtx->streams[encPkt->stream_index]->time_base);
            av_interleaved_write_frame(outFmtCtx, encPkt);
            av_packet_unref(encPkt);
        }
        av_packet_free(&encPkt);
    };

    while (av_read_frame(inFmtCtx, pkt) >= 0) {
        if (m_cancelRequested) {
            av_packet_unref(pkt);
            break;
        }
        {
            QMutexLocker locker(&m_pauseMutex);
            while (m_paused && !m_cancelRequested) {
                m_pauseCondition.wait(&m_pauseMutex);
            }
        }

        int outIdx = streamMapping[pkt->stream_index];
        if (outIdx < 0) {
            av_packet_unref(pkt);
            continue;
        }

        if (pkt->stream_index == videoStreamIdx) {
            if (avcodec_send_packet(decCtx, pkt) >= 0) {
                while (avcodec_receive_frame(decCtx, decFrame) >= 0) {
                    av_frame_make_writable(encFrame);
                    sws_scale(swsCtx, decFrame->data, decFrame->linesize, 0, decCtx->height,
                              encFrame->data, encFrame->linesize);
                    encFrame->pts = frameCounter++;
                    encodeAndWrite(encFrame);
                    av_frame_unref(decFrame);
                }
            }
            if (totalDuration > 0 && pkt->pts != AV_NOPTS_VALUE) {
                int64_t curUs = av_rescale_q(pkt->pts, inVideoStream->time_base, AV_TIME_BASE_Q);
                emit progressChanged(qBound(0, static_cast<int>((curUs * 100) / totalDuration), 100));
            }
        } else {
            AVStream *inSt = inFmtCtx->streams[pkt->stream_index];
            AVStream *outSt = outFmtCtx->streams[outIdx];
            av_packet_rescale_ts(pkt, inSt->time_base, outSt->time_base);
            pkt->stream_index = outIdx;
            av_interleaved_write_frame(outFmtCtx, pkt);
        }
        av_packet_unref(pkt);
    }

    if (!m_cancelRequested) {
        encodeAndWrite(nullptr);
    }

    av_write_trailer(outFmtCtx);
    cleanup();

    if (m_cancelRequested) {
        QFile::remove(finalOutputPath);
        emit finished(false, "Transcodierung abgebrochen.");
    } else {
        emit progressChanged(100);
        emit finished(true, "Transcodierung erfolgreich abgeschlossen!");
    }
}



