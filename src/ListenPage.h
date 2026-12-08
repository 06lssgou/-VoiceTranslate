#pragma once

#include <QWidget>

#include "StudyStore.h"

class Hotkeys;
class QCheckBox;
class QComboBox;
class QFrame;
class QHBoxLayout;
class QLabel;
class QLineEdit;
class QPushButton;
class QSlider;
class QSpinBox;
class QTimer;

// 听写（听音拼写）+ 听力（连续播放盲听），全部离线：发音走系统 SAPI。
class ListenPage : public QWidget {
    Q_OBJECT
public:
    ListenPage(StudyStore* store, Hotkeys* hk, QWidget* parent = nullptr);

    void activate();

private:
    void setMode(int mode);
    void loadPrefs(); // 0 = 听写, 1 = 听力
    void start();
    void stop();
    void saveSession();  // remember words + cursor for resume
    void resumeSession(); // restore last session if one fits current mode

    // 听写
    void playCurrent();
    void submitAnswer();
    void nextWord(bool autoAdvance);
    void showDictation();

    // 听力
    void playListItem();
    void onListenTick();
    void listenNext();
    void showListenItem();

    StudyStore* m_store = nullptr;
    Hotkeys* m_hk = nullptr;

    QVector<WordEntry> m_words;
    int m_index = 0;
    int m_mode = 0;
    bool m_answered = false;
    int m_correct = 0;
    int m_answeredCount = 0;

    // shared header
    QComboBox* m_source = nullptr;
    QSpinBox* m_count = nullptr;
    QPushButton* m_startBtn = nullptr;
    QPushButton* m_replayBtn = nullptr;
    QPushButton* m_nextBtn = nullptr;
    QLabel* m_info = nullptr;

    // 听写
    QWidget* m_dictPanel = nullptr;
    QLineEdit* m_answer = nullptr;
    QLabel* m_dictFeedback = nullptr;
    QLabel* m_dictProgress = nullptr;

    // 听力
    QWidget* m_listenPanel = nullptr;
    QLabel* m_listenText = nullptr;
    QLabel* m_listenZh = nullptr;
    QCheckBox* m_showText = nullptr;
    QCheckBox* m_showZh = nullptr;
    QSpinBox* m_repeat = nullptr;
    QSpinBox* m_gap = nullptr;
    QSlider* m_rate = nullptr;
    QTimer* m_tick = nullptr;
    QPushButton* m_pauseBtn = nullptr;
    int m_played = 0;
    bool m_paused = false;
    qint64 m_silenceSince = 0;
};
