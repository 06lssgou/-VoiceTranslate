#include "AudioRecorder.h"

#include <QDateTime>
#include <QDebug>
#include <QMutex>
#include <QMutexLocker>
#include <QtMath>
#include <cstring>

namespace {
constexpr int kSampleRate = 16000;
constexpr int kChannels = 1;
constexpr int kBitsPerSample = 16;
constexpr int kBytesPerSample = kBitsPerSample / 8;
constexpr int kBufferDurationMs = 200;
constexpr int kBufferCount = 4;
constexpr int kBufferBytes = kSampleRate * kChannels * kBytesPerSample * kBufferDurationMs / 1000;
constexpr int kBytesPerSecond = kSampleRate * kChannels * kBytesPerSample;
} // namespace

struct AudioRecorder::Impl {
    HWAVEIN hwi = nullptr;
    WAVEHDR headers[kBufferCount];
    QByteArray buffers[kBufferCount];
    QMutex mutex;
    QByteArray raw;
    float peakRecent = 0.0f;
    volatile LONG active = 0;
};

AudioRecorder::AudioRecorder(QObject* parent) : QObject(parent), m_impl(new Impl) {}

AudioRecorder::~AudioRecorder() {
    cancel();
    delete m_impl;
}

bool AudioRecorder::start(QString* error) {
    if (m_recording) {
        if (error) *error = QStringLiteral("正在录音中");
        return false;
    }
    Impl* d = m_impl;
    d->raw.clear();
    d->peakRecent = 0.0f;
    m_level = 0.0f;

    WAVEFORMATEX wf{};
    wf.wFormatTag = WAVE_FORMAT_PCM;
    wf.nChannels = kChannels;
    wf.nSamplesPerSec = kSampleRate;
    wf.wBitsPerSample = kBitsPerSample;
    wf.nBlockAlign = kChannels * kBytesPerSample;
    wf.nAvgBytesPerSec = kSampleRate * wf.nBlockAlign;
    wf.cbSize = 0;

    MMRESULT r = waveInOpen(&d->hwi, WAVE_MAPPER, &wf,
                            reinterpret_cast<DWORD_PTR>(&AudioRecorder::waveInProc),
                            reinterpret_cast<DWORD_PTR>(this), CALLBACK_FUNCTION);
    if (r != MMSYSERR_NOERROR) {
        wchar_t errText[MAXERRORLENGTH] = {};
        waveInGetErrorTextW(r, errText, MAXERRORLENGTH);
        if (error)
            *error = QStringLiteral("打开麦克风失败：%1")
                         .arg(QString::fromWCharArray(errText));
        d->hwi = nullptr;
        return false;
    }

    WAVEINCAPSW caps{};
    if (waveInGetDevCapsW(WAVE_MAPPER, &caps, sizeof(caps)) == MMSYSERR_NOERROR)
        m_deviceName = QString::fromWCharArray(caps.szPname);
    else
        m_deviceName = QStringLiteral("默认麦克风");

    for (int i = 0; i < kBufferCount; ++i) {
        d->buffers[i].resize(kBufferBytes);
        WAVEHDR& h = d->headers[i];
        std::memset(&h, 0, sizeof(h));
        h.lpData = d->buffers[i].data();
        h.dwBufferLength = static_cast<DWORD>(kBufferBytes);
        if (waveInPrepareHeader(d->hwi, &h, sizeof(h)) != MMSYSERR_NOERROR) {
            if (error) *error = QStringLiteral("录音缓冲区初始化失败");
            cancel();
            return false;
        }
        waveInAddBuffer(d->hwi, &h, sizeof(h));
    }

    r = waveInStart(d->hwi);
    if (r != MMSYSERR_NOERROR) {
        if (error) *error = QStringLiteral("启动录音失败");
        cancel();
        return false;
    }

    d->active = 1;
    m_recording = true;
    m_startMs = QDateTime::currentMSecsSinceEpoch();
    qInfo() << "[rec] winmm started, device" << m_deviceName;
    return true;
}

void CALLBACK AudioRecorder::waveInProc(HWAVEIN /*hwi*/, UINT uMsg, DWORD_PTR dwInstance,
                                        DWORD_PTR dwParam1, DWORD_PTR /*dwParam2*/) {
    if (uMsg != WIM_DATA)
        return;
    auto* self = reinterpret_cast<AudioRecorder*>(dwInstance);
    if (self && self->m_impl)
        self->handleWaveData(dwParam1);
}

void AudioRecorder::handleWaveData(quintptr headerPtr) {
    Impl* d = m_impl;
    auto* h = reinterpret_cast<WAVEHDR*>(headerPtr);

    bool requeue = false;
    {
        QMutexLocker lock(&d->mutex);
        if (d->active && h && h->dwBytesRecorded > 0) {
            d->raw.append(h->lpData, static_cast<int>(h->dwBytesRecorded));
            const qint16* s = reinterpret_cast<const qint16*>(h->lpData);
            const int n = static_cast<int>(h->dwBytesRecorded) / 2;
            float peak = 0.0f;
            for (int i = 0; i < n; ++i)
                peak = qMax(peak, qAbs(s[i] / 32768.0f));
            d->peakRecent = peak;
            requeue = true;
        }
    }
    if (requeue)
        waveInAddBuffer(d->hwi, h, sizeof(WAVEHDR)); // requeue outside the lock
}

int AudioRecorder::elapsedMs() const {
    if (!m_recording || m_startMs == 0)
        return 0;
    return static_cast<int>(QDateTime::currentMSecsSinceEpoch() - m_startMs);
}

QVector<float> AudioRecorder::stop(int* durationMs) {
    if (!m_recording) {
        if (durationMs) *durationMs = 0;
        return {};
    }
    Impl* d = m_impl;

    {
        QMutexLocker lock(&d->mutex);
        d->active = 0;
    }
    waveInStop(d->hwi);
    waveInReset(d->hwi); // returns all buffers; waits for callbacks
    for (int i = 0; i < kBufferCount; ++i)
        waveInUnprepareHeader(d->hwi, &d->headers[i], sizeof(WAVEHDR));
    waveInClose(d->hwi);
    d->hwi = nullptr;

    m_recording = false;

    QByteArray raw;
    {
        QMutexLocker lock(&d->mutex);
        raw.swap(d->raw);
    }

    const int ms = static_cast<int>(static_cast<qint64>(raw.size()) * 1000 / kBytesPerSecond);
    if (durationMs)
        *durationMs = ms;
    qInfo() << "[rec] winmm stop, ms" << ms << "bytes" << raw.size();

    // 16 kHz mono int16 -> float; DC offset removal + gentle normalization
    const int n = raw.size() / kBytesPerSample;
    QVector<float> out(n);
    const qint16* s = reinterpret_cast<const qint16*>(raw.constData());
    double mean = 0.0;
    for (int i = 0; i < n; ++i) {
        out[i] = s[i] / 32768.0f;
        mean += out[i];
    }
    if (n > 0) {
        mean /= n;
        float peak = 1e-6f;
        for (float& v : out) {
            v -= static_cast<float>(mean);
            peak = qMax(peak, qAbs(v));
        }
        const float gain = peak > 0.01f ? qMin(4.0f, 0.9f / peak) : 1.0f;
        for (float& v : out) v = qBound(-1.0f, v * gain, 1.0f);
    }

    m_startMs = 0;
    m_level = 0.0f;
    return out;
}

void AudioRecorder::cancel() {
    if (m_recording) {
        stop(nullptr);
        return;
    }
    // defensive cleanup
    Impl* d = m_impl;
    if (d->hwi) {
        QMutexLocker lock(&d->mutex);
        d->active = 0;
        waveInReset(d->hwi);
        for (int i = 0; i < kBufferCount; ++i)
            waveInUnprepareHeader(d->hwi, &d->headers[i], sizeof(WAVEHDR));
        waveInClose(d->hwi);
        d->hwi = nullptr;
    }
}

float AudioRecorder::levelPercent() const {
    Impl* d = m_impl;
    QMutexLocker lock(&d->mutex);
    return d->peakRecent;
}
