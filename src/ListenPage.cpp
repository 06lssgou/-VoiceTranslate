#include "ListenPage.h"

#include "Hotkeys.h"
#include "SoundFeedback.h"
#include "Speaker.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

ListenPage::ListenPage(StudyStore* store, Hotkeys* hk, QWidget* parent)
    : QWidget(parent), m_store(store), m_hk(hk) {
    m_source = new QComboBox(this);
    m_source->setObjectName(QStringLiteral("bookCombo"));
    m_source->addItem(QStringLiteral("已学过的词"));
    m_source->addItem(QStringLiteral("词书随机"));

    m_count = new QSpinBox(this);
    m_count->setObjectName(QStringLiteral("newSpin"));
    m_count->setRange(5, 100);
    m_count->setSingleStep(5);
    m_count->setValue(20);
    m_count->setPrefix(QStringLiteral("数量 "));

    auto* modeRow = new QHBoxLayout;
    modeRow->setSpacing(8);

    auto* dictTab = new QPushButton(QStringLiteral("听写"), this);
    dictTab->setObjectName(QStringLiteral("segBtn"));
    dictTab->setCheckable(true);
    dictTab->setChecked(true);
    auto* listenTab = new QPushButton(QStringLiteral("听力"), this);
    listenTab->setObjectName(QStringLiteral("segBtn"));
    listenTab->setCheckable(true);
    listenTab->setAutoExclusive(true);
    dictTab->setAutoExclusive(true);
    modeRow->addWidget(dictTab);
    modeRow->addWidget(listenTab);
    modeRow->addStretch();
    modeRow->addWidget(m_source);
    modeRow->addWidget(m_count);
    modeRow->addStretch();

    m_dictProgress = new QLabel(this);
    m_dictProgress->setObjectName(QStringLiteral("chipLabel"));
    m_dictProgress->hide();

    // ---- 听写 ----
    m_dictPanel = new QWidget(this);
    auto* dictLay = new QVBoxLayout(m_dictPanel);
    dictLay->setContentsMargins(0, 0, 0, 0);
    dictLay->setSpacing(12);

    auto* dictCard = new QFrame(m_dictPanel);
    dictCard->setObjectName(QStringLiteral("card"));
    auto* dictCardLay = new QVBoxLayout(dictCard);
    dictCardLay->setContentsMargins(22, 20, 22, 20);
    dictCardLay->setSpacing(14);

    auto* icon = new QLabel(QStringLiteral("🔊"), dictCard);
    icon->setObjectName(QStringLiteral("listenIcon"));
    icon->setAlignment(Qt::AlignCenter);
    dictCardLay->addWidget(icon);

    m_answer = new QLineEdit(dictCard);
    m_answer->setObjectName(QStringLiteral("quizEdit"));
    m_answer->setPlaceholderText(QStringLiteral("听读音，在这里拼出单词…"));
    m_answer->setAlignment(Qt::AlignCenter);
    dictCardLay->addWidget(m_answer);

    m_dictFeedback = new QLabel(QStringLiteral("点「播放读音」开始"), dictCard);
    m_dictFeedback->setObjectName(QStringLiteral("cardMeaning"));
    m_dictFeedback->setAlignment(Qt::AlignCenter);
    m_dictFeedback->setWordWrap(true);
    dictCardLay->addWidget(m_dictFeedback);

    dictLay->addWidget(dictCard, 1);

    m_replayBtn = new QPushButton(QStringLiteral("播放读音"), m_dictPanel);
    m_replayBtn->setObjectName(QStringLiteral("translateBtn"));
    m_nextBtn = new QPushButton(QStringLiteral("下一个"), m_dictPanel);
    m_nextBtn->setObjectName(QStringLiteral("gradeBtn"));
    m_nextBtn->setEnabled(false);
    auto* dictBtns = new QHBoxLayout;
    dictBtns->setSpacing(10);
    dictBtns->addStretch();
    dictBtns->addWidget(m_replayBtn);
    dictBtns->addWidget(m_nextBtn);
    dictBtns->addStretch();
    dictLay->addLayout(dictBtns);

    // ---- 听力 ----
    m_listenPanel = new QWidget(this);
    auto* listenLay = new QVBoxLayout(m_listenPanel);
    listenLay->setContentsMargins(0, 0, 0, 0);
    listenLay->setSpacing(12);

    auto* listenCard = new QFrame(m_listenPanel);
    listenCard->setObjectName(QStringLiteral("card"));
    auto* lc = new QVBoxLayout(listenCard);
    lc->setContentsMargins(22, 20, 22, 20);
    lc->setSpacing(12);

    m_listenText = new QLabel(listenCard);
    m_listenText->setObjectName(QStringLiteral("listenText"));
    m_listenText->setWordWrap(true);
    m_listenText->setAlignment(Qt::AlignCenter);
    m_listenText->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lc->addWidget(m_listenText, 1);

    m_listenZh = new QLabel(listenCard);
    m_listenZh->setObjectName(QStringLiteral("cardUsage"));
    m_listenZh->setWordWrap(true);
    m_listenZh->setAlignment(Qt::AlignCenter);
    lc->addWidget(m_listenZh);
    listenLay->addWidget(listenCard, 1);

    m_showText = new QCheckBox(QStringLiteral("显示原文"), m_listenPanel);
    m_showZh = new QCheckBox(QStringLiteral("显示译文"), m_listenPanel);
    m_showText->setObjectName(QStringLiteral("optCheck"));
    m_showZh->setObjectName(QStringLiteral("optCheck"));

    m_repeat = new QSpinBox(m_listenPanel);
    m_repeat->setObjectName(QStringLiteral("newSpin"));
    m_repeat->setRange(1, 5);
    m_repeat->setValue(2);
    m_repeat->setPrefix(QStringLiteral("每段 "));
    m_repeat->setSuffix(QStringLiteral(" 遍"));

    m_gap = new QSpinBox(m_listenPanel);
    m_gap->setObjectName(QStringLiteral("newSpin"));
    m_gap->setRange(1, 15);
    m_gap->setValue(3);
    m_gap->setPrefix(QStringLiteral("停顿 "));
    m_gap->setSuffix(QStringLiteral(" 秒"));

    m_rate = new QSlider(Qt::Horizontal, m_listenPanel);
    m_rate->setObjectName(QStringLiteral("rateSlider"));
    m_rate->setRange(-10, 5);
    m_rate->setFixedWidth(150);
    if (m_store)
        m_rate->setValue(m_store->voiceRate());

    auto* rateLabel = new QLabel(QStringLiteral("语速"), m_listenPanel);
    rateLabel->setObjectName(QStringLiteral("cardHint"));

    auto* listenCtl = new QHBoxLayout;
    listenCtl->setSpacing(12);
    listenCtl->addWidget(m_showText);
    listenCtl->addWidget(m_showZh);
    listenCtl->addStretch();
    listenCtl->addWidget(m_repeat);
    listenCtl->addWidget(m_gap);
    listenCtl->addSpacing(10);
    listenCtl->addWidget(rateLabel);
    listenCtl->addWidget(m_rate);

    m_pauseBtn = new QPushButton(QStringLiteral("暂停"), m_listenPanel);
    m_pauseBtn->setObjectName(QStringLiteral("gradeBtn"));
    auto* listenReplay = new QPushButton(QStringLiteral("重播本段"), m_listenPanel);
    listenReplay->setObjectName(QStringLiteral("gradeBtn"));
    auto* nextSegBtn = new QPushButton(QStringLiteral("下一段"), m_listenPanel);
    nextSegBtn->setObjectName(QStringLiteral("gradeBtn"));
    auto* listenBtns = new QHBoxLayout;
    listenBtns->setSpacing(10);
    listenBtns->addStretch();
    listenBtns->addWidget(listenReplay);
    listenBtns->addWidget(m_pauseBtn);
    listenBtns->addWidget(nextSegBtn);
    listenBtns->addStretch();

    listenLay->addLayout(listenCtl);
    listenLay->addLayout(listenBtns);

    m_info = new QLabel(this);
    m_info->setObjectName(QStringLiteral("cardHint"));
    m_info->setWordWrap(true);

    m_startBtn = new QPushButton(QStringLiteral("开始"), this);
    m_startBtn->setObjectName(QStringLiteral("translateBtn"));

    auto* startRow = new QHBoxLayout;
    startRow->addWidget(m_startBtn);
    startRow->addWidget(m_dictProgress);
    startRow->addStretch();

    m_tick = new QTimer(this);
    m_tick->setInterval(250);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);
    root->addLayout(modeRow);
    root->addLayout(startRow);
    root->addWidget(m_dictPanel, 1);
    root->addWidget(m_listenPanel, 1);
    root->addWidget(m_info);
    m_listenPanel->hide();

    auto setModeFromButtons = [this, dictTab, listenTab](int mode) {
        dictTab->setChecked(mode == 0);
        listenTab->setChecked(mode == 1);
        setMode(mode);
    };
    connect(dictTab, &QPushButton::clicked, this, [setModeFromButtons]() { setModeFromButtons(0); });
    connect(listenTab, &QPushButton::clicked, this, [setModeFromButtons]() { setModeFromButtons(1); });
    connect(m_startBtn, &QPushButton::clicked, this, &ListenPage::start);
    connect(m_replayBtn, &QPushButton::clicked, this, &ListenPage::playCurrent);
    connect(m_nextBtn, &QPushButton::clicked, this, [this]() { nextWord(false); });
    connect(m_answer, &QLineEdit::returnPressed, this, &ListenPage::submitAnswer);
    connect(m_pauseBtn, &QPushButton::clicked, this, [this]() {
        m_paused = !m_paused;
        m_pauseBtn->setText(m_paused ? QStringLiteral("继续") : QStringLiteral("暂停"));
        if (m_paused) {
            Speaker::stop();
        } else {
            // The silence clock kept running while paused; without this reset
            // resuming would instantly count as "gap over" and skip ahead.
            m_silenceSince = QDateTime::currentMSecsSinceEpoch();
        }
    });
    connect(listenReplay, &QPushButton::clicked, this, [this]() {
        m_played = 0;
        playListItem();
    });
    connect(nextSegBtn, &QPushButton::clicked, this, [this]() {
        m_played = 0;
        listenNext();
    });
    connect(m_rate, &QSlider::valueChanged, this, [this](int v) {
        Speaker::setRate(v);
        if (m_store)
            m_store->setVoiceRate(v);
    });
    connect(m_showText, &QCheckBox::toggled, this, [this]() { showListenItem(); });
    connect(m_showZh, &QCheckBox::toggled, this, [this]() { showListenItem(); });
    connect(m_tick, &QTimer::timeout, this, &ListenPage::onListenTick);

    if (m_hk) {
        m_hk->bind(this, QStringLiteral("dict_replay"), [this]() { playCurrent(); });
        m_hk->bind(this, QStringLiteral("dict_next"), [this]() {
            if (m_answered)
                nextWord(false);
            else
                submitAnswer();
        });
        m_hk->bind(this, QStringLiteral("list_next"), [this]() {
            m_played = 0;
            listenNext();
        });
    }

    loadPrefs();
    if (m_store && m_store->listenPref(QStringLiteral("mode")) == QLatin1String("1"))
        setModeFromButtons(1);
    auto savePref = [this](const char* key, const QString& value) {
        if (m_store)
            m_store->setListenPref(QString::fromLatin1(key), value);
    };
    connect(m_source, &QComboBox::currentIndexChanged, this,
            [savePref, this](int i) { savePref("source", QString::number(i)); });
    connect(m_count, &QSpinBox::valueChanged, this,
            [savePref](int v) { savePref("count", QString::number(v)); });
    connect(m_repeat, &QSpinBox::valueChanged, this,
            [savePref](int v) { savePref("repeat", QString::number(v)); });
    connect(m_gap, &QSpinBox::valueChanged, this,
            [savePref](int v) { savePref("gap", QString::number(v)); });
    connect(m_showText, &QCheckBox::toggled, this,
            [savePref](bool on) { savePref("showtext", on ? "1" : "0"); });
    connect(m_showZh, &QCheckBox::toggled, this,
            [savePref](bool on) { savePref("showzh", on ? "1" : "0"); });
}

void ListenPage::loadPrefs() {
    if (!m_store || !m_store->isOpen())
        return;
    const int src = m_store->listenPref(QStringLiteral("source")).toInt();
    m_source->setCurrentIndex(qBound(0, src, 1));
    const int count = m_store->listenPref(QStringLiteral("count")).toInt();
    if (count > 0)
        m_count->setValue(qBound(5, count, 100));
    const int repeat = m_store->listenPref(QStringLiteral("repeat")).toInt();
    if (repeat > 0)
        m_repeat->setValue(qBound(1, repeat, 5));
    const int gap = m_store->listenPref(QStringLiteral("gap")).toInt();
    if (gap > 0)
        m_gap->setValue(qBound(1, gap, 15));
    m_showText->setChecked(m_store->listenPref(QStringLiteral("showtext")) == QLatin1String("1"));
    m_showZh->setChecked(m_store->listenPref(QStringLiteral("showzh")) == QLatin1String("1"));
}

void ListenPage::setMode(int mode) {
    if (mode == m_mode)
        return;
    m_mode = mode;
    stop();
    if (m_store)
        m_store->setListenPref(QStringLiteral("mode"), QString::number(mode));
    m_dictPanel->setVisible(mode == 0);
    m_listenPanel->setVisible(mode == 1);
    // The progress chip belongs to dictation; hide it for listening.
    m_dictProgress->setVisible(mode == 0 && !m_dictProgress->text().isEmpty());
    m_replayBtn->setVisible(true);
    m_info->setText(mode == 0 ? QStringLiteral("听写：听读音，拼出单词，回车提交")
                              : QStringLiteral("听力：连续播放，先盲听再看原文"));
    m_startBtn->setText(mode == 0 ? QStringLiteral("开始听写") : QStringLiteral("开始播放"));
}

void ListenPage::activate() {
    if (!m_store || !m_store->isOpen()) {
        m_info->setText(QStringLiteral("词库未找到，听写与听力不可用"));
        return;
    }
    if (m_words.isEmpty())
        resumeSession(); // pick up where the last session stopped
    if (m_words.isEmpty()) {
        m_info->setText(m_mode == 0
                            ? QStringLiteral("选好词源和数量后点「开始听写」；建议先背几天单词再来听写")
                            : QStringLiteral("选好词源和数量后点「开始播放」"));
    } else if (m_index < m_words.size()) {
        if (m_mode == 0)
            showDictation();
        else
            showListenItem();
        m_paused = true;
        m_tick->stop();
        if (m_pauseBtn)
            m_pauseBtn->setText(QStringLiteral("继续"));
        m_info->setText(QStringLiteral("已恢复上次进度（第 %1 / %2 段），点「开始」从头，"
                                       "或按快捷键继续播放")
                            .arg(m_index + 1)
                            .arg(m_words.size()));
    }
}

void ListenPage::saveSession() {
    if (!m_store || !m_store->isOpen())
        return;
    if (m_words.isEmpty()) {
        m_store->setListenPref(QStringLiteral("session"), QString());
        return;
    }
    QJsonObject o;
    o.insert(QStringLiteral("mode"), m_mode);
    o.insert(QStringLiteral("index"), m_index);
    o.insert(QStringLiteral("played"), m_played);
    o.insert(QStringLiteral("correct"), m_correct);
    o.insert(QStringLiteral("answered"), m_answeredCount);
    o.insert(QStringLiteral("source"), m_source->currentIndex());
    QJsonArray words;
    for (const WordEntry& e : m_words)
        words.append(e.word);
    o.insert(QStringLiteral("words"), words);
    m_store->setListenPref(QStringLiteral("session"),
                           QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
}

void ListenPage::resumeSession() {
    if (!m_store || !m_store->isOpen())
        return;
    const QString raw = m_store->listenPref(QStringLiteral("session"));
    if (raw.isEmpty())
        return;
    const QJsonObject o = QJsonDocument::fromJson(raw.toUtf8()).object();
    if (o.value(QStringLiteral("mode")).toInt() != m_mode)
        return; // different mode: leave the old session for that mode
    QStringList words;
    for (const QJsonValue& v : o.value(QStringLiteral("words")).toArray())
        words << v.toString();
    if (words.isEmpty())
        return;
    m_words.clear();
    for (const QString& w : words) {
        const WordEntry e = m_store->entryFor(w);
        if (!e.word.isEmpty())
            m_words.append(e);
    }
    if (m_words.isEmpty()) // dictionary no longer has these words
        return;
    m_index = qMin(o.value(QStringLiteral("index")).toInt(), m_words.size() - 1);
    m_played = o.value(QStringLiteral("played")).toInt();
    m_correct = o.value(QStringLiteral("correct")).toInt();
    m_answeredCount = o.value(QStringLiteral("answered")).toInt();
    m_answered = false;
}

void ListenPage::start() {
    if (!m_store || !m_store->isOpen()) {
        m_info->setText(QStringLiteral("词库未找到，无法开始"));
        return;
    }
    const int count = m_count->value();
    const bool onlyLearned = m_source->currentIndex() == 0;
    m_words = m_store->practiceWords(count, onlyLearned);
    if (m_words.isEmpty()) {
        m_info->setText(QStringLiteral("没有可播放的词（%1）。先切到另一个词源，或去背单词页学几个词")
                            .arg(onlyLearned ? QStringLiteral("已学词为空")
                                             : QStringLiteral("词书里没有单词")));
        return;
    }
    m_index = 0;
    m_answered = false;
    m_correct = 0;
    m_answeredCount = 0;
    m_played = 0;
    m_paused = false;
    m_pauseBtn->setText(QStringLiteral("暂停"));
    m_info->setText(QString());

    if (m_mode == 0) {
        showDictation();
        playCurrent();
    } else {
        showListenItem();
        playListItem();
        m_tick->start();
    }
    saveSession();
}

void ListenPage::stop() {
    m_tick->stop();
    m_paused = true;
    if (m_pauseBtn)
        m_pauseBtn->setText(QStringLiteral("继续"));
    Speaker::stop();
}

// ---------------- 听写 ----------------

void ListenPage::showDictation() {
    const bool has = m_index < m_words.size();
    m_dictProgress->show();
    m_dictProgress->setText(has ? QStringLiteral("第 %1 / %2 · 答对 %3")
                                      .arg(m_index + 1)
                                      .arg(m_words.size())
                                      .arg(m_correct)
                                : QStringLiteral("完成"));
    m_answer->clear();
    m_answer->setEnabled(true);
    m_nextBtn->setEnabled(false);
    m_answered = false;
    m_dictFeedback->setText(QStringLiteral("点「播放读音」听这个词"));
    m_dictFeedback->setStyleSheet(QString());
}

void ListenPage::playCurrent() {
    if (m_index >= m_words.size())
        return;
    if (!Speaker::speak(m_words.at(m_index).word))
        m_dictFeedback->setText(QStringLiteral("系统没有可用的英文语音"));
    m_answer->setFocus();
}

void ListenPage::submitAnswer() {
    if (m_index >= m_words.size() || m_answered)
        return;
    const WordEntry& e = m_words.at(m_index);
    const QString given = m_answer->text().trimmed();
    if (given.isEmpty()) {
        m_dictFeedback->setText(QStringLiteral("先拼一下，空着不算答"));
        return;
    }
    const bool ok = given.compare(e.word, Qt::CaseInsensitive) == 0;
    m_answered = true;
    ++m_answeredCount;
    if (ok)
        ++m_correct;
    if (m_store)
        m_store->recordQuiz(e.word, ok);
    saveSession();
    if (ok)
        SoundFeedback::correct();
    else
        SoundFeedback::wrong();

    m_answer->setEnabled(false);
    m_nextBtn->setEnabled(true);
    m_dictFeedback->setStyleSheet(ok ? QStringLiteral("color:#16a34a;")
                                     : QStringLiteral("color:#dc2626;"));
    if (ok) {
        m_dictFeedback->setText(QStringLiteral("✓ %1").arg(e.word));
        // Only auto-advance if the user has not already moved on by hand.
        const int at = m_index;
        QTimer::singleShot(900, this, [this, at]() {
            if (m_index == at)
                nextWord(true);
        });
    } else {
        QString line = QStringLiteral("✗ 正确写法：%1").arg(e.word);
        if (!e.phonetic.isEmpty())
            line += QStringLiteral("  /%1/").arg(e.phonetic);
        if (!e.translation.isEmpty())
            line += QStringLiteral("\n%1").arg(e.translation);
        m_dictFeedback->setText(line);
        Speaker::speak(e.word); // hear the right spelling
    }
}

void ListenPage::nextWord(bool) {
    if (m_index + 1 >= m_words.size()) {
        const int pct = m_answeredCount ? int(m_correct * 100.0 / m_answeredCount) : 0;
        m_dictProgress->setText(QStringLiteral("完成"));
        m_dictFeedback->setStyleSheet(QStringLiteral("color:#16a34a;"));
        m_dictFeedback->setText(QStringLiteral("本轮结束：答对 %1 / %2（%3%）")
                                    .arg(m_correct)
                                    .arg(m_answeredCount)
                                    .arg(pct));
        m_answer->setEnabled(false);
        m_nextBtn->setEnabled(false);
        m_index = m_words.size();
        return;
    }
    ++m_index;
    saveSession();
    showDictation();
    playCurrent();
}

// ---------------- 听力 ----------------

void ListenPage::showListenItem() {
    if (m_index >= m_words.size()) {
        m_listenText->setText(QStringLiteral("播放结束"));
        m_listenZh->setText(QString());
        return;
    }
    const WordEntry& e = m_words.at(m_index);
    const ExampleSentence ex = m_store ? m_store->exampleFor(e.word) : ExampleSentence {};
    const QString en = ex.en.isEmpty() ? e.word : ex.en;
    const QString zh = ex.en.isEmpty() ? e.translation : ex.zh;

    m_listenText->setText(m_showText->isChecked() ? en
                                                  : QStringLiteral("第 %1 / %2 段").arg(m_index + 1)
                                                       .arg(m_words.size()));
    m_listenZh->setText(m_showZh->isChecked() ? zh : QString());
}

void ListenPage::playListItem() {
    if (m_index >= m_words.size())
        return;
    const WordEntry& e = m_words.at(m_index);
    const ExampleSentence ex = m_store ? m_store->exampleFor(e.word) : ExampleSentence {};
    const QString en = ex.en.isEmpty() ? e.word : ex.en;
    if (!Speaker::speak(en))
        m_info->setText(QStringLiteral("系统没有可用的英文语音"));
    m_silenceSince = 0;
}

void ListenPage::onListenTick() {
    if (m_paused || m_mode != 1)
        return;
    if (Speaker::isSpeaking()) {
        m_silenceSince = 0;
        return;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!m_silenceSince)
        m_silenceSince = now;
    const qint64 gapMs = m_gap->value() * 1000;
    if (now - m_silenceSince < gapMs)
        return;

    if (m_played + 1 < m_repeat->value()) {
        ++m_played;
        m_silenceSince = 0;
        playListItem();
        return;
    }
    m_played = 0;
    m_silenceSince = 0;
    listenNext();
}

void ListenPage::listenNext() {
    if (m_index + 1 >= m_words.size()) {
        m_tick->stop();
        m_index = m_words.size();
        showListenItem();
        m_info->setText(QStringLiteral("全部播放完毕，可点「开始播放」再来一轮"));
        return;
    }
    ++m_index;
    saveSession();
    showListenItem();
    playListItem();
}
