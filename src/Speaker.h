#pragma once

#include <QString>
#include <QStringList>

// Offline English pronunciation through the Windows SAPI voice.
class Speaker {
public:
    // Returns false when no English voice is installed.
    static bool speak(const QString& text);

    // Installed English voices, by their display description.
    static QStringList englishVoices();
    // "" (or an unknown name) falls back to the system default English voice.
    static void setVoice(const QString& name);
    static void setRate(int rate); // SAPI rate: -10 (slow) .. 10 (fast)

    // Async playback control (Speak() is non-blocking).
    static bool isSpeaking();
    static void stop();
};
