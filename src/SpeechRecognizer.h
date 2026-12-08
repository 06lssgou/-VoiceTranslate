#pragma once

#include <QObject>
#include <QString>
#include <QVector>

struct whisper_context;

// Offline speech recognition using whisper.cpp.
// Model loading and transcription run on a worker thread (QtConcurrent).
class SpeechRecognizer : public QObject {
    Q_OBJECT
public:
    explicit SpeechRecognizer(QObject* parent = nullptr);
    ~SpeechRecognizer() override;

    void setModelPath(const QString& path) { m_modelPath = path; }
    QString modelPath() const { return m_modelPath; }

    bool isModelReady() const { return m_ctx != nullptr; }
    bool isBusy() const { return m_busy; }

    // Loads the model asynchronously. Emits modelLoaded / modelLoadFailed.
    void loadModelAsync();
    // Transcribes 16 kHz mono float samples asynchronously.
    void transcribeAsync(const QVector<float>& samples);

signals:
    void modelLoaded();
    void modelLoadFailed(const QString& error);
    void transcribed(const QString& text);
    void transcribeFailed(const QString& error);

private:
    QString m_modelPath;
    whisper_context* m_ctx = nullptr;
    bool m_busy = false;
};
