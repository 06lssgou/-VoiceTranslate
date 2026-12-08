#include "MainWindow.h"

#include "AudioRecorder.h"
#include "EstimatePage.h"
#include "Hotkeys.h"
#include "HotkeysDialog.h"
#include "ListenPage.h"
#include "QuizPage.h"
#include "SentencePage.h"
#include "SpeechRecognizer.h"
#include "StudyPage.h"
#include "TakeWord.h"
#include "Translator.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QDebug>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScreen>
#include <QShortcut>
#include <QShowEvent>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

namespace {
QString findDataFile(const QString& rel) {
    const QStringList bases = {
        QCoreApplication::applicationDirPath(),
        QCoreApplication::applicationDirPath() + QStringLiteral("/.."),
        QDir::currentPath(),
    };
    for (const QString& b : bases) {
        const QString p = QDir(b).absoluteFilePath(rel);
        if (QFileInfo::exists(p))
            return p;
    }
    return {};
}
} // namespace

MainWindow::MainWindow(QWidget* parent) : QWidget(parent) {
    setWindowTitle(QStringLiteral("英语学习 · 中英互译"));
    resize(1100, 700);    if (auto* scr = QGuiApplication::primaryScreen()) {
        const QRect av = scr->availableGeometry();
        const int w = qMin(width(), av.width() - 40);
        const int h = qMin(height(), av.height() - 40);
        resize(w, h);
    }

    m_translator = new Translator(this);
    m_recorder = new AudioRecorder(this);
    m_recognizer = new SpeechRecognizer(this);

    // Open the offline dictionary and the study store before pages are built.
    m_dict.open(findDataFile(QStringLiteral("data/ecdict.db")));
    const QString progressPath =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
        QStringLiteral("/study.db");
    m_studyOpen = m_study.open(findDataFile(QStringLiteral("data/ecdict.db")), progressPath);

    m_hotkeys = new Hotkeys(&m_study, this);
    m_take = new TakeWord(&m_dict, this);
    connect(m_hotkeys, &Hotkeys::changed, this, &MainWindow::syncTakeHotkey);

    auto* brand = new QVBoxLayout;
    auto* title = new QLabel(QStringLiteral("英语学习"), this);
    title->setObjectName(QStringLiteral("title"));
    auto* subtitle = new QLabel(
        QStringLiteral("离线词典 · 语音翻译 · 背单词 · 听写 —— 打字或说话都能用"), this);
    subtitle->setObjectName(QStringLiteral("subtitle"));
    brand->setSpacing(2);
    brand->addWidget(title);
    brand->addWidget(subtitle);

    m_navTranslate = new QPushButton(QStringLiteral("翻译"), this);
    m_navStudy = new QPushButton(QStringLiteral("背单词"), this);
    m_navQuiz = new QPushButton(QStringLiteral("测验"), this);
    m_navSentence = new QPushButton(QStringLiteral("短句翻译"), this);
    m_navListen = new QPushButton(QStringLiteral("听写·听力"), this);
    m_navEstimate = new QPushButton(QStringLiteral("词汇量"), this);
    for (QPushButton* b : {m_navTranslate, m_navStudy, m_navQuiz, m_navSentence, m_navListen,
                           m_navEstimate}) {
        b->setObjectName(QStringLiteral("navBtn"));
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setCursor(Qt::PointingHandCursor);
    }
    m_navTranslate->setChecked(true);

    auto* nav = new QWidget(this);
    nav->setObjectName(QStringLiteral("navBar"));
    auto* navLayout = new QHBoxLayout(nav);
    navLayout->setContentsMargins(4, 4, 4, 4);
    navLayout->setSpacing(2);
    for (QPushButton* b : {m_navTranslate, m_navStudy, m_navQuiz, m_navSentence, m_navListen,
                           m_navEstimate})
        navLayout->addWidget(b);

    auto* titleRow = new QHBoxLayout;
    titleRow->setSpacing(16);
    titleRow->addLayout(brand);
    titleRow->addStretch();

    m_input = new QPlainTextEdit(this);
    m_input->setPlaceholderText(
        QStringLiteral("在这里输入中文或英文的单词 / 句子…\n空着时按「空格」按住说话"));
    m_input->setObjectName(QStringLiteral("input"));
    m_input->setMinimumHeight(180);

    m_output = new QPlainTextEdit(this);
    m_output->setReadOnly(true);
    m_output->setPlaceholderText(QStringLiteral("翻译结果会显示在这里（可选中复制）"));
    m_output->setObjectName(QStringLiteral("output"));
    m_output->setMinimumHeight(180);

    m_micBtn = new QPushButton(QStringLiteral("🎤 空格说话"), this);
    m_micBtn->setObjectName(QStringLiteral("micBtn"));
    m_translateBtn = new QPushButton(QStringLiteral("翻译"), this);
    m_translateBtn->setObjectName(QStringLiteral("translateBtn"));
    m_translateBtn->setDefault(true);

    auto* takeBtn = new QPushButton(QStringLiteral("取词"), this);
    takeBtn->setObjectName(QStringLiteral("miniBtn"));
    takeBtn->setToolTip(QStringLiteral("复制/选中英文后点这里，或按全局取词热键"));

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("status"));

    auto* btnRow = new QHBoxLayout;
    btnRow->setSpacing(10);
    btnRow->addWidget(m_micBtn);
    btnRow->addWidget(takeBtn);
    btnRow->addStretch();
    btnRow->addWidget(m_translateBtn);

    auto* translatePage = new QWidget(this);
    auto* tLayout = new QVBoxLayout(translatePage);
    tLayout->setContentsMargins(0, 0, 0, 0);
    tLayout->setSpacing(10);
    tLayout->addWidget(m_input, 1);
    tLayout->addWidget(m_output, 1);
    tLayout->addLayout(btnRow);

    m_studyPage = new StudyPage(&m_study, m_hotkeys, this);
    m_quizPage = new QuizPage(&m_study, m_hotkeys, this);
    m_sentencePage = new SentencePage(this);
    m_listenPage = new ListenPage(&m_study, m_hotkeys, this);
    m_estimatePage = new EstimatePage(&m_study, this);

    m_stack = new QStackedWidget(this);
    for (QWidget* page : {static_cast<QWidget*>(translatePage), static_cast<QWidget*>(m_studyPage),
                          static_cast<QWidget*>(m_quizPage),
                          static_cast<QWidget*>(m_sentencePage),
                          static_cast<QWidget*>(m_listenPage),
                          static_cast<QWidget*>(m_estimatePage)})
        m_stack->addWidget(page);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(26, 20, 26, 16);
    root->setSpacing(12);
    root->addLayout(titleRow);
    auto* navRow = new QHBoxLayout;
    navRow->setSpacing(0);
    navRow->addWidget(nav);
    navRow->addStretch();
    root->addLayout(navRow);
    root->addWidget(m_stack, 1);
    root->addWidget(m_status);

    applyStyle();
    buildPages(translatePage);
    m_micBtn->setText(QStringLiteral("🎤 %1 说话").arg(
        Hotkeys::display(m_hotkeys->sequence(QStringLiteral("mic")))));

    connect(m_translateBtn, &QPushButton::clicked, this, &MainWindow::onTranslateClicked);
    connect(m_micBtn, &QPushButton::clicked, this, &MainWindow::onMicClicked);
    connect(takeBtn, &QPushButton::clicked, this, [this]() { m_take->takeNow(); });
    connect(m_translator, &Translator::finished, this, &MainWindow::onTranslateFinished);
    connect(m_translator, &Translator::failed, this, &MainWindow::onTranslateFailed);
    connect(m_recognizer, &SpeechRecognizer::transcribed, this, &MainWindow::onTranscribed);
    connect(m_recognizer, &SpeechRecognizer::transcribeFailed, this,
            [this](const QString& e) {
                qInfo() << "[ui] transcribe failed:" << e;
                // always restore the buttons, otherwise one failed attempt
                // (e.g. nothing heard) leaves the mic permanently disabled
                m_micBtn->setEnabled(m_modelReady);
                m_translateBtn->setEnabled(true);
                setStatus(e, true);
            });
    connect(m_recognizer, &SpeechRecognizer::modelLoaded, this, &MainWindow::onModelLoaded);
    connect(m_recognizer, &SpeechRecognizer::modelLoadFailed, this,
            [this](const QString& e) {
                qInfo() << "[ui] model load failed:" << e;
                setStatus(e, true);
            });

    // Load whisper model (or report that it is missing)
    const QString modelPath = findDataFile(QStringLiteral("models/ggml-base.bin"));
    if (modelPath.isEmpty()) {
        setStatus(QStringLiteral("未找到语音模型 models/ggml-base.bin，语音功能不可用（文字翻译正常）"), true);
        m_micBtn->setEnabled(false);
    } else {
        m_recognizer->setModelPath(modelPath);
        m_recognizer->loadModelAsync();
        setStatus(QStringLiteral("正在加载语音模型…"));
        m_micBtn->setEnabled(false);
    }
}

void MainWindow::applyStyle() {
    // One accent colour, a segmented nav pill, and card surfaces for every page.
    setStyleSheet(QStringLiteral(R"(
        QWidget { background: #f4f6fb; font-family: "Microsoft YaHei UI", "Segoe UI";
                  font-size: 14px; color: #1f2329; }
        QLabel { background: transparent; }
        QLabel#title { font-size: 23px; font-weight: 700; color: #171a21; letter-spacing: 1px; }
        QLabel#subtitle { font-size: 12px; color: #8a8f99; }

        QWidget#navBar { background: #e9edf5; border-radius: 12px; }
        QPushButton#navBtn {
            background: transparent; border: none; border-radius: 9px;
            padding: 7px 15px; font-size: 13px; color: #5b6470;
        }
        QPushButton#navBtn:hover { color: #1d4ed8; }
        QPushButton#navBtn:checked { background: #ffffff; color: #1d4ed8; font-weight: 600;
                                     border: 1px solid #dfe4ee; }

        QPlainTextEdit, QLineEdit {
            background: #ffffff; border: 1px solid #e1e5ee; border-radius: 12px;
            padding: 11px 13px; font-size: 15px; color: #1f2329;
        }
        QPlainTextEdit#output { background: #fafbfe; color: #10131a; }
        QPlainTextEdit:focus, QLineEdit:focus { border: 1px solid #4f6df5;
                                                background: #ffffff; }
        QLineEdit#quizEdit { font-size: 17px; letter-spacing: 1px; }

        QPushButton {
            background: #ffffff; border: 1px solid #dbe0ea; border-radius: 10px;
            padding: 9px 20px; font-size: 14px; color: #1f2329;
        }
        QPushButton:hover { background: #f2f5fb; border-color: #c6cede; }
        QPushButton:pressed { background: #e8edf8; }
        QPushButton:disabled { color: #b0b6be; background: #f3f4f6; border-color: #e5e7eb; }
        QPushButton#translateBtn {
            background: #4f6df5; border: none; color: #ffffff; font-weight: 600;
            padding: 10px 30px;
        }
        QPushButton#translateBtn:hover { background: #3f5ce8; }
        QPushButton#micBtn { min-width: 130px; }
        QPushButton#micBtn[recording="true"] {
            background: #ef4444; border: none; color: #ffffff; font-weight: 600;
        }
        QPushButton#miniBtn { padding: 5px 13px; font-size: 12px; border-radius: 8px;
                              color: #5b6470; }
        QPushButton#modeBtn {
            background: #ffffff; border: 1px solid #dbe0ea; border-radius: 9px;
            padding: 6px 14px; font-size: 13px; color: #5b6470;
        }
        QPushButton#modeBtn:checked {
            background: #e9efff; border: 1px solid #4f6df5; color: #2743c9; font-weight: 600;
        }
        QPushButton#segBtn {
            background: #e9edf5; border: none; border-radius: 9px; padding: 6px 18px;
            font-size: 13px; color: #5b6470;
        }
        QPushButton#segBtn:checked { background: #ffffff; color: #1d4ed8; font-weight: 600;
                                     border: 1px solid #dfe4ee; }

        QLabel#status { font-size: 12px; color: #8a8f99; }
        QLabel#headLine { font-size: 12px; color: #8a8f99; }
        QLabel#chipLabel {
            background: #e9efff; border-radius: 999px; padding: 4px 12px;
            font-size: 12px; color: #2743c9; font-weight: 600;
        }
        QSpinBox, QTimeEdit {
            background: #ffffff; border: 1px solid #dbe0ea; border-radius: 9px;
            padding: 4px 8px; font-size: 13px; color: #1f2329; min-width: 86px;
        }
        QSpinBox::up-button, QSpinBox::down-button { width: 16px; border: none; }
        QComboBox#bookCombo {
            background: #ffffff; border: 1px solid #dbe0ea; border-radius: 9px;
            padding: 4px 10px; font-size: 13px; color: #1f2329; min-width: 130px;
        }
        QComboBox#bookCombo::drop-down { border: none; width: 20px; }
        QComboBox#bookCombo QAbstractItemView {
            background: #ffffff; border: 1px solid #dbe0ea; selection-background-color: #e9efff;
            selection-color: #2743c9; outline: none;
        }

        QFrame#card {
            background: #ffffff; border: 1px solid #e6eaf3; border-radius: 16px;
        }
        QLabel#cardWord { font-size: 36px; font-weight: 700; color: #171a21; }
        QLabel#cardPhon { font-size: 14px; color: #8a8f99; }
        QLabel#cardMeaning { font-size: 15px; color: #333a42; }
        QLabel#cardUsage { font-size: 12px; color: #5b6470; }
        QLabel#cardHint { font-size: 12px; color: #aab0b8; }
        QLabel#doneLabel { font-size: 19px; color: #16a34a; font-weight: 600; }
        QPushButton#gradeBtn { padding: 10px 26px; font-weight: 600; border-radius: 11px; }
        QPushButton#gradeBtn[kind="known"] { background: #e7f8ee; border: 1px solid #86efac;
                                            color: #15803d; }
        QPushButton#gradeBtn[kind="fuzzy"] { background: #fdf5da; border: 1px solid #fcd34d;
                                             color: #b45309; }
        QPushButton#gradeBtn[kind="unknown"] { background: #fdeaea; border: 1px solid #fca5a5;
                                               color: #b91c1c; }
        QPushButton#gradeBtn:disabled { background: #f3f4f6; border: 1px solid #e5e7eb;
                                        color: #b0b6be; }

        QLabel#quizWord { font-size: 32px; font-weight: 700; color: #171a21; }
        QLabel#quizChinese { font-size: 19px; font-weight: 600; color: #171a21; }
        QLabel#quizFeedback { font-size: 15px; font-weight: 600; color: #16a34a; }
        QPushButton#optionBtn { text-align: left; padding: 12px 16px; font-size: 14px;
                                border-radius: 11px; }
        QPushButton#optionBtn[correct="true"] { background: #e7f8ee; border: 1px solid #86efac;
                                                color: #15803d; }
        QPushButton#optionBtn[wrong="true"] { background: #fdeaea; border: 1px solid #fca5a5;
                                              color: #b91c1c; }

        QLabel#listenIcon { font-size: 40px; }
        QLabel#listenText { font-size: 22px; font-weight: 600; color: #171a21; line-height: 150%; }
        QCheckBox#optCheck { font-size: 13px; color: #5b6470; spacing: 6px; }
        QSlider#rateSlider::groove:horizontal { height: 4px; background: #dfe4ee;
                                                border-radius: 2px; }
        QSlider#rateSlider::handle:horizontal { width: 14px; height: 14px; margin: -5px 0;
                                                border-radius: 7px; background: #4f6df5; }
        QSlider#rateSlider::sub-page:horizontal { background: #4f6df5; border-radius: 2px; }

        QScrollArea#hkScroll { background: transparent; }
        QScrollArea#hkScroll > QWidget > QWidget { background: transparent; }
        QGroupBox#hkGroup { background: #ffffff; border: 1px solid #e6eaf3; border-radius: 14px;
                            margin-top: 10px; font-weight: 600; color: #171a21; }
        QGroupBox#hkGroup::title { subcontrol-origin: margin; left: 14px; padding: 0 6px; }
        QLineEdit#hkEdit, QKeySequenceEdit {
            background: #ffffff; border: 1px solid #dbe0ea; border-radius: 9px;
            padding: 5px 10px; min-width: 150px;
        }
        QLabel#dialogTip { font-size: 12px; color: #8a8f99; }
    )"));
}

void MainWindow::buildPages(QWidget* translatePage) {
    // 翻译页：空格按住说话（输入框有文字时空格照常打字）
    m_hotkeys->hold(
        translatePage, QStringLiteral("mic"),
        [this]() { return m_modelReady && !m_recorder->isRecording() &&
                         m_input->toPlainText().trimmed().isEmpty(); },
        [this]() { startRecording(); }, [this]() { stopAndTranscribe(); });
    m_hotkeys->bind(translatePage, QStringLiteral("translate"), [this]() {
        onTranslateClicked();
    });

    const QList<QPushButton*> navs{m_navTranslate, m_navStudy, m_navQuiz, m_navSentence,
                                   m_navListen, m_navEstimate};
    m_navs = navs;
    auto switchTo = [this, navs](int index) {
        qInfo() << "[ui] switch page" << index;
        m_stack->setCurrentIndex(index);
        if (index >= 0 && index < navs.size())
            navs.at(index)->setChecked(true);
        switch (index) {
        case 1:
            m_studyPage->activate();
            setStatus(m_studyOpen
                          ? QStringLiteral("背单词：按空格看释义，再选认识程度")
                          : QStringLiteral("词库未找到，单词功能不可用"),
                      !m_studyOpen);
            break;
        case 2:
            m_quizPage->activate();
            setStatus(m_studyOpen ? QStringLiteral("测验：选择或拼写答案")
                                  : QStringLiteral("词库未找到，测验不可用"),
                      !m_studyOpen);
            break;
        case 3:
            m_sentencePage->activate();
            setStatus(QStringLiteral("短句翻译：翻译整句后回车提交，对照标准译文"));
            break;
        case 4:
            m_listenPage->activate();
            setStatus(QStringLiteral("听写 Ctrl+R 重播 · Ctrl+Enter 提交；听力 Ctrl+J 下一段"));
            break;
        case 5:
            m_estimatePage->activate();
            setStatus(QStringLiteral("词汇量：按词频分层抽样，自评后给出估算"));
            break;
        default:
            m_input->setFocus();
            setStatus(QStringLiteral("就绪"));
        }
    };
    connect(m_navTranslate, &QPushButton::clicked, this, [switchTo]() { switchTo(0); });
    connect(m_navStudy, &QPushButton::clicked, this, [switchTo]() { switchTo(1); });
    connect(m_navQuiz, &QPushButton::clicked, this, [switchTo]() { switchTo(2); });
    connect(m_navSentence, &QPushButton::clicked, this, [switchTo]() { switchTo(3); });
    connect(m_navListen, &QPushButton::clicked, this, [switchTo]() { switchTo(4); });
    connect(m_navEstimate, &QPushButton::clicked, this, [switchTo]() { switchTo(5); });

    for (int i = 0; i < 6; ++i) {
        m_hotkeys->bind(this, QStringLiteral("tab%1").arg(i + 1), [switchTo, i]() {
            switchTo(i);
        });
    }

    // live recording meter (also proves the UI stays responsive while recording)
    m_levelTimer = new QTimer(this);
    m_levelTimer->setInterval(150);
    connect(m_levelTimer, &QTimer::timeout, this, [this]() {
        if (!m_recorder->isRecording())
            return;
        setStatus(QStringLiteral("录音中 %1 秒 · 音量 %2% · 松开结束")
                      .arg(m_recorder->elapsedMs() / 1000.0, 0, 'f', 1)
                      .arg(int(m_recorder->levelPercent() * 100.0f)));
    });

    m_hotkeys->bind(this, QStringLiteral("hk"), [this, translatePage]() {
        HotkeysDialog dlg(m_hotkeys, translatePage->window());
        dlg.exec();
    });

    syncTakeHotkey();
}

void MainWindow::syncTakeHotkey() {
    const QString seq = m_hotkeys->sequence(QStringLiteral("take"))
                            .toString(QKeySequence::PortableText);
    m_take->setHotkey(seq);
    if (!m_take->error().isEmpty())
        qInfo() << "[take]" << m_take->error();
}

void MainWindow::goPage(int index) {
    if (index < 0 || index >= m_navs.size())
        return;
    m_navs.at(index)->click();
}

void MainWindow::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    static bool first = true;
    if (first) {
        first = false;
        // The first exec may run before RegisterHotKey gets a usable window;
        // re-check so the status line tells the truth either way.
        QTimer::singleShot(0, this, [this]() {
            if (!m_modelReady)
                return;
            setStatus(QStringLiteral("就绪 · 按 %1 说话 · 取词 %2")
                          .arg(Hotkeys::display(m_hotkeys->sequence(QStringLiteral("mic"))),
                               m_take->enabled()
                                   ? Hotkeys::display(
                                         m_hotkeys->sequence(QStringLiteral("take")))
                                   : QStringLiteral("不可用（点「取词」按钮）")));
        });
    }
}

void MainWindow::setStatus(const QString& text, bool error) {
    m_status->setText(text);
    m_status->setStyleSheet(error ? QStringLiteral("color:#dc2626;")
                                  : QStringLiteral("color:#8a8f99;"));
}

QString MainWindow::detectLanguage(const QString& text) {
    for (const QChar c : text) {
        const ushort u = c.unicode();
        if ((u >= 0x4E00 && u <= 0x9FFF) || (u >= 0x3400 && u <= 0x4DBF))
            return QStringLiteral("zh-CN");
    }
    return QStringLiteral("en");
}

void MainWindow::onTranslateClicked() { translateCurrentInput(); }

void MainWindow::translateCurrentInput() {
    const QString text = m_input->toPlainText().trimmed();
    if (text.isEmpty()) {
        setStatus(QStringLiteral("请先输入要翻译的内容"), true);
        return;
    }
    const QString from = detectLanguage(text);

    // 1) Offline dictionary for single words / short phrases: show all senses.
    if (m_dict.isOpen()) {
        if (from != QStringLiteral("zh-CN") &&
            Dictionary::isEnglishLookupCandidate(text)) {
            if (const auto entry = m_dict.lookup(text)) {
                m_output->setPlainText(*entry);
                m_translateBtn->setEnabled(true);
                setStatus(QStringLiteral("离线词典：全部常用释义"));
                return;
            }
        } else if (from == QStringLiteral("zh-CN") &&
                   Dictionary::isChineseLookupCandidate(text)) {
            if (const auto entry = m_dict.reverseLookup(text)) {
                m_output->setPlainText(QStringLiteral("“%1” 相关的英文候选：\n\n%2")
                                           .arg(text, *entry));
                m_translateBtn->setEnabled(true);
                setStatus(QStringLiteral("离线词典：中文反查英文"));
                return;
            }
        }
    }

    // 2) Fall back to machine translation for sentences / unknown words.
    const QString to = (from == QStringLiteral("zh-CN")) ? QStringLiteral("en")
                                                        : QStringLiteral("zh-CN");
    m_translateBtn->setEnabled(false);
    setStatus(from == QStringLiteral("zh-CN")
                  ? QStringLiteral("正在翻译：中文 → English…")
                  : QStringLiteral("正在翻译：English → 中文…"));
    m_translator->translate(text, from, to);
}

void MainWindow::onTranslateFinished(const QString& text) {
    m_output->setPlainText(text);
    m_translateBtn->setEnabled(true);
    setStatus(QStringLiteral("完成"));
}

void MainWindow::onTranslateFailed(const QString& error) {
    m_translateBtn->setEnabled(true);
    setStatus(error, true);
}

void MainWindow::startRecording() {
    if (m_recorder->isRecording())
        return;
    if (!m_modelReady) {
        setStatus(QStringLiteral("语音模型还未加载完成"), true);
        return;
    }
    QString err;
    if (!m_recorder->start(&err)) {
        setStatus(err, true);
        return;
    }
    qInfo() << "[ui] recording start";
    m_micBtn->setProperty("recording", true);
    m_micBtn->style()->unpolish(m_micBtn);
    m_micBtn->style()->polish(m_micBtn);
    m_micBtn->setText(QStringLiteral("● 正在录音"));
    setStatus(QStringLiteral("录音中…（%1）说完松开").arg(m_recorder->deviceName()));
    m_levelTimer->start();
}

void MainWindow::stopAndTranscribe() {
    if (!m_recorder->isRecording())
        return;
    qInfo() << "[ui] recording stop";
    m_levelTimer->stop();
    int ms = 0;
    QVector<float> samples = m_recorder->stop(&ms);
    m_micBtn->setProperty("recording", false);
    m_micBtn->style()->unpolish(m_micBtn);
    m_micBtn->style()->polish(m_micBtn);
    m_micBtn->setText(QStringLiteral("🎤 %1 说话")
                          .arg(Hotkeys::display(m_hotkeys->sequence(QStringLiteral("mic")))));
    m_micBtn->setEnabled(true);

    if (samples.isEmpty()) {
        setStatus(QStringLiteral("没有录到声音（录音时长 %1 秒，请检查麦克风）")
                      .arg(ms / 1000.0, 0, 'f', 1), true);
        return;
    }
    float peak = 0.0f;
    for (float v : samples)
        peak = qMax(peak, qAbs(v));
    setStatus(QStringLiteral("录音 %1 秒，音量 %2%，正在识别…")
                  .arg(ms / 1000.0, 0, 'f', 1)
                  .arg(int(peak * 100.0f)));
    m_micBtn->setEnabled(false);
    m_translateBtn->setEnabled(false);
    m_recognizer->transcribeAsync(samples);
}

void MainWindow::onMicClicked() {
    if (m_recorder->isRecording())
        stopAndTranscribe();
    else
        startRecording();
}

void MainWindow::onTranscribed(const QString& text) {
    qInfo() << "[ui] transcribed:" << text;
    m_micBtn->setEnabled(true);
    m_translateBtn->setEnabled(true);
    m_input->setPlainText(text);
    setStatus(QStringLiteral("已识别：") + text);
    translateCurrentInput();
}

void MainWindow::onModelLoaded() {
    m_modelReady = true;
    m_micBtn->setEnabled(true);
    setStatus(QStringLiteral("就绪"));
}
