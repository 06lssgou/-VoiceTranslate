#pragma once

#include <QWidget>

#include "StudyStore.h"

class QFrame;
class QLabel;
class QPushButton;

// 词汇量测试：按词频分层抽样，自评认识/不认识，给出估算区间。
class EstimatePage : public QWidget {
    Q_OBJECT
public:
    EstimatePage(StudyStore* store, QWidget* parent = nullptr);

    void activate();

private:
    enum State { Intro, Running, Result };

    void setState(State state);
    void begin();
    void answer(bool known);
    void showQuestion();
    void finish();
    void markKnown();

    StudyStore* m_store = nullptr;
    State m_state = Intro;

    QStringList m_pool;     // active book, ordered by exam frequency
    QVector<int> m_picked;  // sampled indices into m_pool
    QVector<int> m_band;    // band id per sampled question
    int m_q = 0;
    int m_known = 0;
    QVector<int> m_bandKnown; // known count per band
    QVector<int> m_bandTotal; // sampled per band
    QStringList m_knownWords;

    QLabel* m_title = nullptr;
    QLabel* m_wordLabel = nullptr;
    QLabel* m_body = nullptr;
    QLabel* m_phon = nullptr;
    QLabel* m_progress = nullptr;
    QFrame* m_card = nullptr;
    QWidget* m_introPanel = nullptr;
    QWidget* m_quizPanel = nullptr;
    QWidget* m_resultPanel = nullptr;
    QPushButton* m_startBtn = nullptr;
    QPushButton* m_no = nullptr;
    QPushButton* m_yes = nullptr;
    QPushButton* m_markBtn = nullptr;
    QLabel* m_result = nullptr;
};
