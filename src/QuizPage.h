#pragma once

#include <QWidget>

#include "StudyStore.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTimer;
class Hotkeys;

// Quiz: English -> Chinese multiple choice, or Chinese -> English spelling.
class QuizPage : public QWidget {
    Q_OBJECT
public:
    explicit QuizPage(StudyStore* store, Hotkeys* hk, QWidget* parent = nullptr);

    void activate();

private:
    enum Mode { Choice, Spell };

    void setMode(Mode m);
    void nextQuestion();
    void answerChoice(int index);
    void submitSpell();
    void afterAnswer(bool correct, const QString& rightText);
    void updateStats();
    void refreshBooks();
    void switchBook(int index);
    void importBook();
    void speakTarget();
    static QString firstSense(const QString& translation);
    static QString fullerSense(const QString& translation);
    static bool spellingMatches(const QString& typed, const QString& answer);

    StudyStore* m_store = nullptr;
    Hotkeys* m_hk = nullptr;
    Mode m_mode = Choice;
    WordEntry m_target;
    QVector<QPair<WordEntry, int>> m_wrong; // word + questions left before re-ask
    int m_answered = 0;
    int m_correct = 0;
    bool m_locked = false;

    QLabel* m_head = nullptr;
    QPushButton* m_choiceMode = nullptr;
    QPushButton* m_spellMode = nullptr;
    QComboBox* m_bookCombo = nullptr;
    QPushButton* m_importBtn = nullptr;
    QPushButton* m_wrongOnlyBtn = nullptr;
    QPushButton* m_speakBtn = nullptr;
    bool m_bookSwitching = false;
    bool m_wrongOnly = false;

    QLabel* m_quizWord = nullptr;
    QLabel* m_quizChinese = nullptr;
    QLineEdit* m_edit = nullptr;
    QPushButton* m_submit = nullptr;
    QWidget* m_spellBox = nullptr;
    QWidget* m_choiceBox = nullptr;
    QVector<QPushButton*> m_options;
    QLabel* m_feedback = nullptr;
    QTimer* m_nextTimer = nullptr;
    bool m_hasTarget = false;
    QString m_targetBook;
};
