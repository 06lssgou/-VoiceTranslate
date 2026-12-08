#include "EstimatePage.h"

#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSet>
#include <QVBoxLayout>

namespace {
constexpr int kBands = 10;
constexpr int kPerBand = 6;
} // namespace

EstimatePage::EstimatePage(StudyStore* store, QWidget* parent)
    : QWidget(parent), m_store(store) {
    m_title = new QLabel(QStringLiteral("词汇量测试"), this);
    m_title->setObjectName(QStringLiteral("cardWord"));

    m_progress = new QLabel(this);
    m_progress->setObjectName(QStringLiteral("chipLabel"));

    // ---- intro ----
    m_introPanel = new QWidget(this);
    auto* introLay = new QVBoxLayout(m_introPanel);
    introLay->setContentsMargins(0, 0, 0, 0);
    introLay->setSpacing(14);

    m_body = new QLabel(m_introPanel);
    m_body->setObjectName(QStringLiteral("cardMeaning"));
    m_body->setWordWrap(true);

    m_startBtn = new QPushButton(QStringLiteral("开始测试"), m_introPanel);
    m_startBtn->setObjectName(QStringLiteral("translateBtn"));
    auto* startRow = new QHBoxLayout;
    startRow->addStretch();
    startRow->addWidget(m_startBtn);
    startRow->addStretch();

    introLay->addStretch();
    introLay->addWidget(m_body);
    introLay->addLayout(startRow);
    introLay->addStretch();

    // ---- running ----
    m_quizPanel = new QWidget(this);
    auto* quizLay = new QVBoxLayout(m_quizPanel);
    quizLay->setContentsMargins(0, 0, 0, 0);
    quizLay->setSpacing(14);

    m_card = new QFrame(m_quizPanel);
    m_card->setObjectName(QStringLiteral("card"));
    auto* cardLay = new QVBoxLayout(m_card);
    cardLay->setContentsMargins(26, 26, 26, 26);
    cardLay->setSpacing(10);

    auto* word = new QLabel(m_card);
    word->setObjectName(QStringLiteral("cardWord"));
    word->setAlignment(Qt::AlignCenter);
    word->setWordWrap(true);
    m_wordLabel = word;
    cardLay->addStretch();
    cardLay->addWidget(word);
    m_phon = new QLabel(m_card);
    m_phon->setObjectName(QStringLiteral("cardPhon"));
    m_phon->setAlignment(Qt::AlignCenter);
    cardLay->addWidget(m_phon);
    cardLay->addStretch();

    quizLay->addWidget(m_card, 1);

    m_no = new QPushButton(QStringLiteral("不认识"), m_quizPanel);
    m_no->setObjectName(QStringLiteral("gradeBtn"));
    m_no->setProperty("kind", QStringLiteral("unknown"));
    m_yes = new QPushButton(QStringLiteral("认识"), m_quizPanel);
    m_yes->setObjectName(QStringLiteral("gradeBtn"));
    m_yes->setProperty("kind", QStringLiteral("known"));
    auto* answerRow = new QHBoxLayout;
    answerRow->setSpacing(16);
    answerRow->addStretch();
    answerRow->addWidget(m_no);
    answerRow->addWidget(m_yes);
    answerRow->addStretch();
    quizLay->addLayout(answerRow);

    // ---- result ----
    m_resultPanel = new QWidget(this);
    auto* resLay = new QVBoxLayout(m_resultPanel);
    resLay->setContentsMargins(0, 0, 0, 0);
    resLay->setSpacing(14);
    m_result = new QLabel(m_resultPanel);
    m_result->setObjectName(QStringLiteral("cardMeaning"));
    m_result->setWordWrap(true);
    m_markBtn = new QPushButton(QStringLiteral("把认识的词标为已掌握"), m_resultPanel);
    m_markBtn->setObjectName(QStringLiteral("gradeBtn"));
    m_markBtn->setProperty("kind", QStringLiteral("known"));
    auto* again = new QPushButton(QStringLiteral("再测一次"), m_resultPanel);
    again->setObjectName(QStringLiteral("miniBtn"));
    auto* resRow = new QHBoxLayout;
    resRow->addStretch();
    resRow->addWidget(again);
    resRow->addWidget(m_markBtn);
    resRow->addStretch();
    resLay->addStretch();
    resLay->addWidget(m_result);
    resLay->addLayout(resRow);
    resLay->addStretch();

    connect(m_startBtn, &QPushButton::clicked, this, &EstimatePage::begin);
    connect(again, &QPushButton::clicked, this, &EstimatePage::begin);
    connect(m_no, &QPushButton::clicked, this, [this]() { answer(false); });
    connect(m_yes, &QPushButton::clicked, this, [this]() { answer(true); });
    connect(m_markBtn, &QPushButton::clicked, this, &EstimatePage::markKnown);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);
    root->addWidget(m_title);
    root->addWidget(m_progress);
    root->addWidget(m_introPanel, 1);
    root->addWidget(m_quizPanel, 1);
    root->addWidget(m_resultPanel, 1);

    setState(Intro);
}

void EstimatePage::setState(State state) {
    m_state = state;
    m_introPanel->setVisible(state == Intro);
    m_quizPanel->setVisible(state == Running);
    m_resultPanel->setVisible(state == Result);
    if (state == Intro) {
        const int bookTotal = m_store && m_store->isOpen() ? m_store->bookTotal() : 0;
        m_title->setText(QStringLiteral("词汇量测试"));
        m_progress->setText(bookTotal ? QStringLiteral("当前词书共 %1 词").arg(bookTotal)
                                      : QStringLiteral("词库未找到"));
        const int total = m_store && m_store->isOpen() ? m_store->rankedWords().size() : 0;
        // Match the wording to what the sampler can actually pick when the
        // book is small (each band is capped at kPerBand).
        const int bandSize = total / kBands;
        int sample = 0;
        if (bandSize > 0) {
            for (int b = 0; b < kBands; ++b) {
                const int lo = b * bandSize;
                const int hi = (b == kBands - 1) ? total : (b + 1) * bandSize;
                sample += qMin(kPerBand, qMax(1, hi - lo));
            }
        } else {
            sample = kBands * kPerBand;
        }
        m_body->setText(
            QStringLiteral("系统按考试词频从当前词书里分层抽 %1 个词，只看单词判断认不认识。\n"
                           "认识的词按所在词频段的占比换算成总量，结果是一个区间估计，误差大约 ±15%%。\n"
                           "做完可以选择把认识的词标成已掌握，之后不会重复出现在每日队列里。")
                .arg(sample));
    } else if (state == Result) {
        m_title->setText(QStringLiteral("测试结果"));
        m_progress->setText(QString());
    }
}

void EstimatePage::activate() {
    if (m_state == Running)
        return;
    m_pool.clear();
    setState(Intro);
}

void EstimatePage::begin() {
    if (!m_store || !m_store->isOpen()) {
        m_body->setText(QStringLiteral("词库未找到，无法测试"));
        return;
    }
    m_pool = m_store->rankedWords();
    if (m_pool.size() < kBands * 2) {
        m_body->setText(QStringLiteral("当前词书只有 %1 个词，词太少测不准。换一本词书再试")
                            .arg(m_pool.size()));
        return;
    }
    m_picked.clear();
    m_band.clear();
    m_bandKnown = QVector<int>(kBands, 0);
    m_bandTotal = QVector<int>(kBands, 0);
    m_knownWords.clear();
    m_q = 0;
    m_known = 0;

    const int n = m_pool.size();
    const int bandSize = n / kBands;
    for (int b = 0; b < kBands; ++b) {
        const int lo = b * bandSize;
        const int hi = (b == kBands - 1) ? n : (b + 1) * bandSize;
        const int span = qMax(1, hi - lo);
        const int take = qMin(kPerBand, span);
        QSet<int> used;
        while (used.size() < take)
            used.insert(lo + int(QRandomGenerator::global()->bounded(span)));
        for (int idx : used) {
            m_picked.append(idx);
            m_band.append(b);
        }
    }
    setState(Running);
    m_title->setText(QStringLiteral("这些词你认识吗？"));
    showQuestion();
}

void EstimatePage::showQuestion() {
    if (m_q >= m_picked.size()) {
        finish();
        return;
    }
    const QString word = m_pool.at(m_picked.at(m_q));
    m_wordLabel->setText(word);
    const WordEntry e = m_store ? m_store->entryFor(word) : WordEntry {};
    m_phon->setText(e.phonetic.isEmpty() ? QString() : QStringLiteral("/%1/").arg(e.phonetic));
    m_progress->setText(QStringLiteral("第 %1 / %2 · 已认识 %3")
                            .arg(m_q + 1)
                            .arg(m_picked.size())
                            .arg(m_known));
}

void EstimatePage::answer(bool known) {
    if (m_state != Running || m_q >= m_picked.size())
        return;
    const int band = m_band.at(m_q);
    ++m_bandTotal[band];
    if (known) {
        ++m_bandKnown[band];
        ++m_known;
        m_knownWords << m_pool.at(m_picked.at(m_q));
    }
    ++m_q;
    showQuestion();
}

void EstimatePage::finish() {
    const int n = m_pool.size();
    const int bandSize = n / kBands;
    double estimate = 0.0;
    QStringList lines;
    for (int b = 0; b < kBands; ++b) {
        const int lo = b * bandSize;
        const int hi = (b == kBands - 1) ? n : (b + 1) * bandSize;
        const int size = qMax(1, hi - lo);
        const double ratio = m_bandTotal[b] ? double(m_bandKnown[b]) / m_bandTotal[b] : 0.0;
        estimate += ratio * size;
        lines << QStringLiteral("  第 %1 段（词频 %2-%3）：%4/%5 认识")
                     .arg(b + 1)
                     .arg(lo + 1)
                     .arg(hi)
                     .arg(m_bandKnown[b])
                     .arg(m_bandTotal[b]);
    }
    const int rounded = int(estimate / 50.0 + 0.5) * 50;
    m_result->setText(QStringLiteral("估算词汇量：约 %1 词（测试样本 %2 词，误差约 ±15%%）\n"
                                     "自评认识 %3 个，占样本 %4%%\n\n%5")
                          .arg(rounded)
                          .arg(m_picked.size())
                          .arg(m_known)
                          .arg(m_known * 100 / qMax(1, m_picked.size()))
                          .arg(lines.join(QLatin1Char('\n'))));
    m_markBtn->setVisible(!m_knownWords.isEmpty());
    m_title->setText(QStringLiteral("估算结果"));
    setState(Result);
}

void EstimatePage::markKnown() {
    if (!m_store || m_knownWords.isEmpty())
        return;
    const auto ret = QMessageBox::question(
        this, QStringLiteral("标记为已掌握"),
        QStringLiteral("把这 %1 个词标为已掌握？\n\n标完后它们不会再进入每日背单词队列，"
                       "仍可以在词书里查到。")
            .arg(m_knownWords.size()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes)
        return;
    int done = 0;
    for (const QString& w : m_knownWords) {
        if (m_store->markMastered(w))
            ++done;
    }
    m_result->setText(m_result->text() +
                      QStringLiteral("\n\n已标记 %1 个词为已掌握。").arg(done));
    m_markBtn->setVisible(false);
}
