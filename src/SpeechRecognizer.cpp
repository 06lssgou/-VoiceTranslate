#include "SpeechRecognizer.h"

#include <QFileInfo>
#include <QThread>
#include <QtConcurrent>

#include "whisper.h"

SpeechRecognizer::SpeechRecognizer(QObject* parent) : QObject(parent) {}

SpeechRecognizer::~SpeechRecognizer() {
    if (m_ctx)
        whisper_free(m_ctx);
}

void SpeechRecognizer::loadModelAsync() {
    if (m_ctx || m_busy)
        return;
    if (!QFileInfo::exists(m_modelPath)) {
        emit modelLoadFailed(QStringLiteral("找不到语音模型文件"));
        return;
    }
    m_busy = true;
    const QString path = m_modelPath;

    auto* watcher = new QFutureWatcher<quintptr>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher]() {
        watcher->deleteLater();
        const quintptr ptr = watcher->result();
        m_busy = false;
        if (!ptr) {
            emit modelLoadFailed(QStringLiteral("模型加载失败（文件可能损坏）"));
            return;
        }
        m_ctx = reinterpret_cast<whisper_context*>(ptr);
        emit modelLoaded();
    });

    watcher->setFuture(QtConcurrent::run([path]() -> quintptr {
        whisper_context_params cparams = whisper_context_default_params();
        cparams.use_gpu = false;
        whisper_context* ctx =
            whisper_init_from_file_with_params(path.toUtf8().constData(), cparams);
        return reinterpret_cast<quintptr>(ctx);
    }));
}

void SpeechRecognizer::transcribeAsync(const QVector<float>& samples) {
    if (m_busy) {
        emit transcribeFailed(QStringLiteral("上一次识别还未结束"));
        return;
    }
    if (!m_ctx) {
        emit transcribeFailed(QStringLiteral("语音模型尚未就绪"));
        return;
    }
    if (samples.size() < 4000) { // < 0.25 s
        emit transcribeFailed(QStringLiteral("录音太短，请多说几个字"));
        return;
    }

    m_busy = true;
    whisper_context* ctx = m_ctx;
    QVector<float> pcm = samples;

    auto* watcher = new QFutureWatcher<QPair<bool, QString>>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher]() {
        watcher->deleteLater();
        const QPair<bool, QString> r = watcher->result();
        m_busy = false;
        if (r.first)
            emit transcribed(r.second);
        else
            emit transcribeFailed(r.second);
    });

    watcher->setFuture(QtConcurrent::run([ctx, pcm]() -> QPair<bool, QString> {
        whisper_full_params wparams =
            whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
        wparams.print_progress = false;
        wparams.print_realtime = false;
        wparams.print_special = false;
        wparams.print_timestamps = false;
        wparams.no_timestamps = true;
        wparams.translate = false;
        wparams.language = nullptr;       // auto-detect Chinese / English
        wparams.detect_language = true;
        wparams.n_threads = qBound(2, QThread::idealThreadCount() - 1, 8);

        if (whisper_full(ctx, wparams, pcm.constData(), pcm.size()) != 0)
            return {false, QStringLiteral("识别失败（whisper_full 返回错误）")};

        const int n = whisper_full_n_segments(ctx);
        QString text;
        for (int i = 0; i < n; ++i) {
            const char* seg = whisper_full_get_segment_text(ctx, i);
            if (seg)
                text += QString::fromUtf8(seg);
        }
        text = text.simplified();
        if (text.isEmpty())
            return {false, QStringLiteral("没有听清，请再说一遍")};
        return {true, text};
    }));
}
