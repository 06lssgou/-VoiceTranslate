#include "SoundFeedback.h"

#include <QThread>
#include <QtGlobal>

#include <vector>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {
// Beep() blocks, so each sequence plays on a throwaway thread to keep the UI
// responsive. One thread per sequence keeps the tones in order.
void playAsync(std::vector<std::pair<unsigned, unsigned>> seq) {
#ifdef Q_OS_WIN
    QThread* t = QThread::create([seq]() {
        for (const auto& s : seq)
            ::Beep(s.first, s.second);
    });
    QObject::connect(t, &QThread::finished, t, &QObject::deleteLater);
    t->start();
#else
    Q_UNUSED(seq);
#endif
}
} // namespace

void SoundFeedback::correct() {
    playAsync({{880, 90}, {1320, 140}}); // rising
}

void SoundFeedback::wrong() {
    playAsync({{420, 180}, {260, 230}}); // falling
}
