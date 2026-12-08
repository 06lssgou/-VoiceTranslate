#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QVector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>

// Windows WinMM (waveIn) recorder. Captures 16 kHz mono 16-bit PCM.
// WinMM is used instead of Qt Multimedia because the FFmpeg audio backend
// was observed to block the GUI thread inside QAudioSource::stop() on this
// machine (the "stop button does nothing" bug).
class AudioRecorder : public QObject {
    Q_OBJECT
public:
    explicit AudioRecorder(QObject* parent = nullptr);
    ~AudioRecorder() override;

    bool isRecording() const { return m_recording; }
    QString deviceName() const { return m_deviceName; }
    float levelPercent() const;
    int elapsedMs() const;

    bool start(QString* error);
    // Returns converted samples; durationMs (if given) is the captured length.
    QVector<float> stop(int* durationMs = nullptr);
    void cancel();

private:
    struct Impl;
    static void CALLBACK waveInProc(HWAVEIN hwi, UINT uMsg, DWORD_PTR dwInstance,
                                    DWORD_PTR dwParam1, DWORD_PTR dwParam2);
    void handleWaveData(quintptr headerPtr);

    Impl* m_impl = nullptr;
    bool m_recording = false;
    QString m_deviceName;
    float m_level = 0.0f;
    qint64 m_startMs = 0;
};
