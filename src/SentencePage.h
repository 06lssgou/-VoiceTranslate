#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;

// Short sentence translation practice: the app shows a sentence in one language,
// you translate it into the other, then the reference translation is revealed.
class SentencePage : public QWidget {
    Q_OBJECT
public:
    explicit SentencePage(QWidget* parent = nullptr);

    void activate();

private:
    void setDirection(bool zhToEn);
    void nextQuestion();
    void submit();

    bool m_zhToEn = true;
    bool m_locked = false;
    int m_index = -1;
    QVector<int> m_order;

    QLabel* m_head = nullptr;
    QPushButton* m_zhEnBtn = nullptr;
    QPushButton* m_enZhBtn = nullptr;
    QLabel* m_prompt = nullptr;
    QLineEdit* m_input = nullptr;
    QPushButton* m_btn = nullptr;
    QLabel* m_ref = nullptr;
};
