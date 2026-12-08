#include "QuizPage.h"

#include "Hotkeys.h"
#include "SoundFeedback.h"
#include "Speaker.h"
#include "StudyPage.h"

#include <QComboBox>
#include <QDebug>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QShortcut>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

QuizPage::QuizPage(StudyStore* store, Hotkeys* hk, QWidget* parent)
    : QWidget(parent), m_store(store), m_hk(hk) {
    setFocusPolicy(Qt::StrongFocus);

    m_head = new QLabel(this);
    m_head->setObjectName(QStringLiteral("headLine"));

    m_choiceMode = new QPushButton(QStringLiteral("英译中选择"), this);
    m_spellMode = new QPushButton(QStringLiteral("看中文拼写"), this);
    for (QPushButton* b : {m_choiceMode, m_spellMode}) {
        b->setObjectName(QStringLiteral("modeBtn"));
        b->setCheckable(true);
        b->setAutoExclusive(true);
    }
    m_choiceMode->setChecked(true);

    auto* topRow = new QHBoxLayout;
    topRow->addWidget(m_head, 1);
    topRow->addWidget(m_choiceMode);
    topRow->addWidget(m_spellMode);

    m_bookCombo = new QComboBox(this);
    m_bookCombo->setObjectName(QStringLiteral("bookCombo"));
    m_bookCombo->setMinimumWidth(140);
    m_bookCombo->setToolTip(QStringLiteral("选择测验使用的词书"));
    m_importBtn = new QPushButton(QStringLiteral("导入词单"), this);
    m_importBtn->setObjectName(QStringLiteral("miniBtn"));
    m_importBtn->setToolTip(QStringLiteral("导入自己的词单：txt，每行一个单词或 序号/单词/音标/词性/释义 表格"));
    m_wrongOnlyBtn = new QPushButton(QStringLiteral("练错词"), this);
    m_wrongOnlyBtn->setObjectName(QStringLiteral("miniBtn"));
    m_wrongOnlyBtn->setCheckable(true);
    m_wrongOnlyBtn->setToolTip(QStringLiteral("只抽当前词书里答错过的词"));
    auto* bookRow = new QHBoxLayout;
    bookRow->setSpacing(8);
    bookRow->addWidget(new QLabel(QStringLiteral("词书"), this));
    bookRow->addWidget(m_bookCombo);
    bookRow->addWidget(m_importBtn);
    bookRow->addWidget(m_wrongOnlyBtn);
    bookRow->addStretch(1);

    // choice mode
    m_quizWord = new QLabel(this);
    m_quizWord->setObjectName(QStringLiteral("quizWord"));
    m_quizWord->setAlignment(Qt::AlignCenter);
    m_quizWord->setWordWrap(true);

    m_choiceBox = new QWidget(this);
    auto* choiceLayout = new QVBoxLayout(m_choiceBox);
    choiceLayout->setContentsMargins(0, 0, 0, 0);
    choiceLayout->setSpacing(10);
    choiceLayout->addWidget(m_quizWord);
    choiceLayout->addSpacing(8);
    for (int i = 0; i < 4; ++i) {
        auto* b = new QPushButton(this);
        b->setObjectName(QStringLiteral("optionBtn"));
        b->setVisible(false);
        m_options.append(b);
        choiceLayout->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, i]() { answerChoice(i); });
    }

    // spell mode
    m_spellBox = new QWidget(this);
    auto* spellLayout = new QVBoxLayout(m_spellBox);
    spellLayout->setContentsMargins(0, 0, 0, 0);
    spellLayout->setSpacing(12);
    m_quizChinese = new QLabel(this);
    m_quizChinese->setObjectName(QStringLiteral("quizChinese"));
    m_quizChinese->setAlignment(Qt::AlignCenter);
    m_quizChinese->setWordWrap(true);
    m_edit = new QLineEdit(this);
    m_edit->setObjectName(QStringLiteral("quizEdit"));
    m_edit->setPlaceholderText(QStringLiteral("输入对应的英文单词，回车提交"));
    m_submit = new QPushButton(QStringLiteral("提交"), this);
    m_submit->setObjectName(QStringLiteral("translateBtn"));
    m_speakBtn = new QPushButton(QStringLiteral("发音"), this);
    m_speakBtn->setObjectName(QStringLiteral("miniBtn"));
    m_speakBtn->setToolTip(QStringLiteral("听发音（知道答案后再听）"));
    auto* editRow = new QHBoxLayout;
    editRow->addWidget(m_edit, 1);
    editRow->addWidget(m_speakBtn);
    editRow->addWidget(m_submit);
    spellLayout->addStretch();
    spellLayout->addWidget(m_quizChinese);
    spellLayout->addSpacing(6);
    spellLayout->addLayout(editRow);
    spellLayout->addStretch();
    m_spellBox->hide();

    m_feedback = new QLabel(this);
    m_feedback->setObjectName(QStringLiteral("quizFeedback"));
    m_feedback->setAlignment(Qt::AlignCenter);
    m_feedback->setWordWrap(true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);
    root->addLayout(topRow);
    root->addLayout(bookRow);
    root->addWidget(m_choiceBox, 1);
    root->addWidget(m_spellBox, 1);
    root->addWidget(m_feedback);

    m_nextTimer = new QTimer(this);
    m_nextTimer->setSingleShot(true);
    m_nextTimer->setInterval(1200);
    connect(m_nextTimer, &QTimer::timeout, this, &QuizPage::nextQuestion);

    connect(m_choiceMode, &QPushButton::clicked, this, [this]() { setMode(Choice); });
    connect(m_spellMode, &QPushButton::clicked, this, [this]() { setMode(Spell); });
    connect(m_submit, &QPushButton::clicked, this, &QuizPage::submitSpell);
    connect(m_edit, &QLineEdit::returnPressed, this, &QuizPage::submitSpell);
    connect(m_importBtn, &QPushButton::clicked, this, &QuizPage::importBook);
    connect(m_speakBtn, &QPushButton::clicked, this, &QuizPage::speakTarget);
    connect(m_wrongOnlyBtn, &QPushButton::toggled, this, [this](bool on) {
        m_wrongOnly = on;
        nextQuestion();
    });
    connect(m_bookCombo, &QComboBox::currentIndexChanged, this,
            [this](int i) { switchBook(i); });

    // Option keys are configurable, and only fire in multiple-choice mode so
    // single letters stay typable while spelling.
    auto optionKey = [this](int i) {
        if (m_mode != Choice || m_locked || i >= m_options.size())
            return;
        if (m_options.at(i)->isVisible())
            answerChoice(i);
    };
    if (m_hk) {
        for (int i = 0; i < 4; ++i)
            m_hk->bind(this, QStringLiteral("opt%1").arg(i + 1),
                       [optionKey, i]() { optionKey(i); });
    } else {
        for (int i = 0; i < 4; ++i) {
            auto* sc = new QShortcut(QKeySequence(Qt::Key_A + i), this);
            sc->setContext(Qt::WidgetWithChildrenShortcut);
            connect(sc, &QShortcut::activated, this, [this, i]() {
                if (m_mode != Choice || m_locked || i >= m_options.size())
                    return;
                if (m_options.at(i)->isVisible())
                    answerChoice(i);
            });
        }
    }

    updateStats();
    if (!m_store || !m_store->isOpen()) {
        m_feedback->setText(QStringLiteral("词库未找到，测验不可用"));
    } else {
        refreshBooks();
        nextQuestion();
    }
}

QString QuizPage::firstSense(const QString& translation) {
    QString line = translation.section(QLatin1Char('\n'), 0, 0).trimmed();
    static const QRegularExpression pos(QStringLiteral("^[a-zA-Z]{1,6}\\.\\s*"));
    while (line.contains(pos) && line.indexOf(pos) == 0)
        line.remove(pos);
    if (line.size() > 36)
        line = line.left(36) + QStringLiteral("…");
    return line;
}

// Spelling prompt: keep the part-of-speech prefixes and up to a few senses
// so the Chinese side gives enough context.
QString QuizPage::fullerSense(const QString& translation) {
    const QStringList lines = translation.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QString out;
    for (const QString& raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty())
            continue;
        if (!out.isEmpty())
            out += QLatin1Char('\n');
        out += line;
        if (out.size() >= 90)
            break;
    }
    if (out.size() > 120)
        out = out.left(120) + QStringLiteral("…");
    return out;
}

void QuizPage::activate() {
    if (!(m_mode == Spell && m_edit->hasFocus()))
        setFocus();
    if (!m_store || !m_store->isOpen())
        return;
    refreshBooks();
    // keep quiz in sync with the wordbook selected on the study page
    if (!m_hasTarget || m_store->activeBook() != m_targetBook)
        nextQuestion();
}

void QuizPage::setMode(Mode m) {
    qInfo() << "[quiz] setMode" << (m == Choice ? "choice" : "spell");
    m_mode = m;
    m_choiceBox->setVisible(m == Choice);
    m_spellBox->setVisible(m == Spell);
    m_feedback->clear();
    nextQuestion();
}

void QuizPage::refreshBooks() {
    if (!m_store || !m_store->isOpen())
        return;
    const QString active = m_store->activeBook();
    auto label = [this](const QString& name) {
        const auto st = m_store->bookStat(name);
        return QStringLiteral("%1（已学 %2/%3）")
            .arg(name.isEmpty() ? QStringLiteral("四级词汇") : name)
            .arg(st.first)
            .arg(st.second);
    };
    m_bookSwitching = true;
    m_bookCombo->clear();
    m_bookCombo->addItem(label(QString()), QString());
    for (const QString& name : m_store->customBooks())
        m_bookCombo->addItem(label(name), name);
    m_bookCombo->setCurrentIndex(qMax(0, m_bookCombo->findData(active)));
    m_bookSwitching = false;
    m_wrongOnlyBtn->setText(QStringLiteral("练错词 %1").arg(m_store->wrongWordCount()));
}

void QuizPage::switchBook(int index) {
    if (m_bookSwitching || !m_store || !m_store->isOpen() || index < 0)
        return;
    const QString name = m_bookCombo->itemData(index).toString();
    if (name == m_store->activeBook())
        return;
    m_store->setActiveBook(name);
    qInfo() << "[quiz] switch book ->" << (name.isEmpty() ? "四级词汇" : name);
    nextQuestion();
}

void QuizPage::importBook() {
    if (!m_store || !m_store->isOpen())
        return;
    const BookImportResult r = StudyPage::importBookWithDialogs(this, m_store);
    refreshBooks();
    if (!r.ok) {
        if (!r.error.isEmpty())
            QMessageBox::warning(this, QStringLiteral("导入词单"), r.error);
        return;
    }
    QString msg = QStringLiteral("已导入「%1」：%2 个单词").arg(r.name).arg(r.found);
    if (r.skipped > 0)
        msg += QStringLiteral("，跳过 %1 个（词典未收录或重复）").arg(r.skipped);
    QMessageBox::information(this, QStringLiteral("导入词单"), msg);
    nextQuestion();
}

void QuizPage::updateStats() {
    QString text = QStringLiteral("已答 %1 · 正确 %2").arg(m_answered).arg(m_correct);
    if (m_answered > 0)
        text += QStringLiteral("（%1%）").arg(m_correct * 100 / m_answered);
    if (!m_wrong.isEmpty())
        text += QStringLiteral(" · 待重做 %1").arg(m_wrong.size());
    m_head->setText(text);
}

void QuizPage::nextQuestion() {
    m_nextTimer->stop();
    if (!m_store || !m_store->isOpen())
        return;

    // wrong answers come back only after a few other questions
    for (auto& p : m_wrong)
        --p.second;
    bool requeued = false;
    for (int i = 0; i < m_wrong.size(); ++i) {
        if (m_wrong.at(i).second <= 0) {
            m_target = m_wrong.at(i).first;
            m_wrong.removeAt(i);
            requeued = true;
            break;
        }
    }
    if (!requeued) {
        if (m_wrongOnly) {
            m_target = m_store->quizWrongTarget();
            if (m_target.word.isEmpty())
                m_target = m_store->quizTarget();
        } else {
            m_target = m_store->quizTarget();
        }
    }
    m_targetBook = m_store->activeBook();

    m_hasTarget = !m_target.word.isEmpty();
    m_locked = false;
    m_feedback->clear();
    if (m_wrongOnly && m_store->wrongWordCount() == 0)
        m_feedback->setText(QStringLiteral("当前词书没有错词，先做普通测验"));
    updateStats();

    if (!m_hasTarget) {
        m_feedback->setText(QStringLiteral("题库读取失败"));
        return;
    }

    if (m_mode == Choice) {
        m_quizWord->setText(m_target.word);
        QStringList seen{firstSense(m_target.translation)};
        QVector<QString> options{firstSense(m_target.translation)};

        const QVector<WordEntry> distractors =
            m_store->quizDistractors(m_target.word, 3);
        for (const WordEntry& d : distractors) {
            const QString sense = firstSense(d.translation);
            if (sense.isEmpty() || seen.contains(sense))
                continue;
            seen.append(sense);
            options.append(sense);
            if (options.size() == 4)
                break;
        }
        while (options.size() < 4)
            options.append(QStringLiteral("—"));

        // shuffle
        for (int i = options.size() - 1; i > 0; --i) {
            const int j = QRandomGenerator::global()->bounded(i + 1);
            options.swapItemsAt(i, j);
        }

        for (int i = 0; i < m_options.size(); ++i) {
            auto* b = m_options.at(i);
            b->setText(QStringLiteral("%1. %2").arg(QChar('A' + i)).arg(options.at(i)));
            b->setToolTip(QStringLiteral("快捷键 %1").arg(QChar('A' + i)));
            b->setProperty("correct", false);
            b->setProperty("wrong", false);
            b->setStyleSheet(QString());
            b->setEnabled(true);
            b->show();
        }
    } else {
        m_quizChinese->setText(fullerSense(m_target.translation));
        m_edit->clear();
        m_edit->setEnabled(true);
        m_submit->setEnabled(true);
        m_edit->setFocus();
    }
}

void QuizPage::answerChoice(int index) {
    if (m_locked || !m_hasTarget)
        return;
    auto* b = m_options.at(index);
    if (!b->isVisible())
        return;

    const QString correctText = firstSense(m_target.translation);
    const bool ok = b->text().endsWith(correctText);

    // highlight correct answer
    for (auto* opt : m_options) {
        if (opt->text().endsWith(correctText)) {
            opt->setProperty("correct", true);
            opt->style()->unpolish(opt);
            opt->style()->polish(opt);
        }
    }
    if (!ok) {
        b->setProperty("wrong", true);
        b->style()->unpolish(b);
        b->style()->polish(b);
    }
    afterAnswer(ok, correctText);
}

bool QuizPage::spellingMatches(const QString& typedRaw, const QString& answerRaw) {
    const QString t = typedRaw.trimmed().toLower();
    const QString a = answerRaw.trimmed().toLower();
    if (t.isEmpty())
        return false;
    if (t == a)
        return true;
    if (a.size() < 3)
        return false;
    QStringList forms{a};
    if (a.endsWith(QLatin1Char('e')))
        forms << a + QLatin1Char('d') << a.left(a.size() - 1) + QStringLiteral("ing");
    if (a.endsWith(QLatin1Char('y')) && a.size() > 1 &&
        !QStringLiteral("aeiou").contains(a.at(a.size() - 2)))
        forms << a.left(a.size() - 1) + QStringLiteral("ies");
    const QChar last = a.at(a.size() - 1);
    if (QStringLiteral("bdfglmnprst").contains(last)) {
        forms << a + last + QStringLiteral("ed") << a + last + QStringLiteral("ing");
    }
    forms << a + QStringLiteral("s") << a + QStringLiteral("es") << a + QStringLiteral("ed")
          << a + QStringLiteral("ing");
    return forms.contains(t);
}

void QuizPage::speakTarget() {
    if (m_hasTarget && !m_target.word.isEmpty())
        Speaker::speak(m_target.word);
}

void QuizPage::submitSpell() {
    if (m_locked || !m_hasTarget)
        return;
    const QString typed = m_edit->text().trimmed();
    if (typed.isEmpty())
        return;
    const bool ok = spellingMatches(typed, m_target.word);
    m_edit->setEnabled(false);
    m_submit->setEnabled(false);
    afterAnswer(ok, m_target.word);
}

void QuizPage::afterAnswer(bool correct, const QString& rightText) {
    m_locked = true;
    ++m_answered;
    if (correct)
        ++m_correct;
    if (m_store && m_hasTarget)
        m_store->recordQuiz(m_target.word, correct);

    if (!m_store || m_store->beepEnabled()) {
        if (correct)
            SoundFeedback::correct();
        else
            SoundFeedback::wrong();
    }

    if (correct) {
        m_feedback->setText(QStringLiteral("✅ 回答正确"));
        m_feedback->setStyleSheet(QStringLiteral("color:#16a34a;"));
    } else {
        m_feedback->setText(QStringLiteral("❌ 正确答案：%1").arg(rightText));
        m_feedback->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_wrong.append({m_target, 3});
    }
    for (auto* opt : m_options)
        opt->setEnabled(false);
    updateStats();
    qInfo() << "[quiz]" << m_target.word << (correct ? "correct" : "wrong");

    m_nextTimer->start();
}
