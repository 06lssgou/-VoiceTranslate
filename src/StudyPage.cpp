#include "StudyPage.h"

#include "Hotkeys.h"
#include "HotkeysDialog.h"
#include "SoundFeedback.h"
#include "Speaker.h"

#include <QAction>
#include <QComboBox>
#include <QDebug>
#include <QDialog>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QShortcut>
#include <QSpinBox>
#include <QStringConverter>
#include <QSystemTrayIcon>
#include <QTextStream>
#include <QTime>
#include <QTimer>
#include <QVBoxLayout>

StudyPage::StudyPage(StudyStore* store, Hotkeys* hk, QWidget* parent)
    : QWidget(parent), m_store(store), m_hk(hk) {
    setFocusPolicy(Qt::StrongFocus);

    m_head = new QLabel(this);
    m_head->setObjectName(QStringLiteral("headLine"));

    m_newSpin = new QSpinBox(this);
    m_newSpin->setObjectName(QStringLiteral("newSpin"));
    m_newSpin->setRange(1, 200);
    m_newSpin->setSingleStep(5);
    m_newSpin->setSuffix(QStringLiteral(" 个/天"));
    m_newSpin->setToolTip(QStringLiteral("每天新学多少个单词（1–200）"));
    m_newSpin->setKeyboardTracking(false);
    m_newSpin->setValue(20);

    auto* headerRow = new QHBoxLayout;
    headerRow->addWidget(m_head, 1);
    headerRow->addWidget(new QLabel(QStringLiteral("每日新词"), this));
    headerRow->addWidget(m_newSpin);

    m_bookCombo = new QComboBox(this);
    m_bookCombo->setObjectName(QStringLiteral("bookCombo"));
    m_bookCombo->setMinimumWidth(140);
    m_bookCombo->setToolTip(QStringLiteral("选择背单词和测验使用的词书"));

    m_importBtn = new QPushButton(QStringLiteral("导入词单"), this);
    m_importBtn->setObjectName(QStringLiteral("miniBtn"));
    m_importBtn->setToolTip(QStringLiteral("导入自己的词单：txt，每行一个单词或 序号/单词/音标/词性/释义 表格（Ctrl+I）"));
    m_manageBtn = new QPushButton(QStringLiteral("管理"), this);
    m_manageBtn->setObjectName(QStringLiteral("miniBtn"));
    m_manageBtn->setToolTip(QStringLiteral("重命名 / 导出 / 合并导入 / 删除当前词书"));
    m_manageBtn->hide();
    m_importInfo = new QLabel(this);
    m_importInfo->setObjectName(QStringLiteral("cardHint"));

    auto* importRow = new QHBoxLayout;
    importRow->setSpacing(8);
    importRow->addWidget(new QLabel(QStringLiteral("词书"), this));
    importRow->addWidget(m_bookCombo);
    importRow->addWidget(m_importBtn);
    importRow->addWidget(m_manageBtn);
    importRow->addWidget(m_importInfo, 1);

    m_word = new QLabel(this);
    m_word->setObjectName(QStringLiteral("cardWord"));
    m_word->setAlignment(Qt::AlignCenter);
    m_word->setWordWrap(true);
    m_word->setAttribute(Qt::WA_TransparentForMouseEvents);

    m_phon = new QLabel(this);
    m_phon->setObjectName(QStringLiteral("cardPhon"));
    m_phon->setAlignment(Qt::AlignCenter);
    m_phon->setAttribute(Qt::WA_TransparentForMouseEvents);

    m_meaning = new QLabel(this);
    m_meaning->setObjectName(QStringLiteral("cardMeaning"));
    m_meaning->setWordWrap(true);
    m_meaning->setAlignment(Qt::AlignHCenter | Qt::AlignTop);
    m_meaning->setAttribute(Qt::WA_TransparentForMouseEvents);

    m_usage = new QLabel(this);
    m_usage->setObjectName(QStringLiteral("cardUsage"));
    m_usage->setWordWrap(true);
    m_usage->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    m_usage->setTextFormat(Qt::RichText);
    m_usage->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_usage->hide();

    m_hint = new QLabel(QStringLiteral("按 空格 或点击卡片查看释义"), this);
    m_hint->setObjectName(QStringLiteral("cardHint"));
    m_hint->setAlignment(Qt::AlignCenter);
    m_hint->setAttribute(Qt::WA_TransparentForMouseEvents);

    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("card"));
    m_card->setCursor(Qt::PointingHandCursor);
    m_card->installEventFilter(this);
    auto* cardLayout = new QVBoxLayout(m_card);
    cardLayout->setContentsMargins(28, 24, 28, 24);
    cardLayout->setSpacing(10);
    cardLayout->addStretch();
    cardLayout->addWidget(m_word);
    cardLayout->addWidget(m_phon);
    cardLayout->addSpacing(6);
    cardLayout->addWidget(m_meaning, 3);
    cardLayout->addWidget(m_usage);
    cardLayout->addWidget(m_hint);
    cardLayout->addStretch();

    m_done = new QLabel(this);
    m_done->setObjectName(QStringLiteral("doneLabel"));
    m_done->setAlignment(Qt::AlignCenter);
    m_done->hide();

    m_unknown = new QPushButton(QStringLiteral("不认识 (1)"), this);
    m_fuzzy = new QPushButton(QStringLiteral("模糊 (2)"), this);
    m_known = new QPushButton(QStringLiteral("认识 (3)"), this);
    for (QPushButton* b : {m_unknown, m_fuzzy, m_known})
        b->setObjectName(QStringLiteral("gradeBtn"));
    m_unknown->setProperty("kind", QStringLiteral("unknown"));
    m_fuzzy->setProperty("kind", QStringLiteral("fuzzy"));
    m_known->setProperty("kind", QStringLiteral("known"));
    m_unknown->setToolTip(QStringLiteral("快捷键 1：标记为不认识"));
    m_fuzzy->setToolTip(QStringLiteral("快捷键 2：标记为模糊"));
    m_known->setToolTip(QStringLiteral("快捷键 3：标记为认识"));

    m_speakBtn = new QPushButton(QStringLiteral("发音"), this);
    m_speakBtn->setObjectName(QStringLiteral("miniBtn"));
    m_speakBtn->setToolTip(QStringLiteral("朗读当前单词"));

    m_settingsBtn = new QPushButton(QStringLiteral("设置"), this);
    m_settingsBtn->setObjectName(QStringLiteral("miniBtn"));
    m_settingsBtn->setToolTip(QStringLiteral("提示音、发音音色/语速、数据备份、错词导出、打卡日历"));

    m_btnRow = new QWidget(this);
    auto* btnLayout = new QHBoxLayout(m_btnRow);
    btnLayout->setContentsMargins(0, 0, 0, 0);
    btnLayout->setSpacing(10);
    btnLayout->addWidget(m_speakBtn);
    btnLayout->addStretch();
    btnLayout->addWidget(m_unknown);
    btnLayout->addWidget(m_fuzzy);
    btnLayout->addWidget(m_known);
    btnLayout->addStretch();

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);
    root->addLayout(headerRow);
    root->addLayout(importRow);
    // the grade row hides when today's queue is empty, so the key button lives
    // with the always-visible word-book controls instead
    importRow->addWidget(m_settingsBtn);
    root->addWidget(m_card, 1);
    root->addWidget(m_done, 1);
    root->addWidget(m_btnRow);

    connect(m_unknown, &QPushButton::clicked, this, [this]() { grade(0); });
    connect(m_fuzzy, &QPushButton::clicked, this, [this]() { grade(1); });
    connect(m_known, &QPushButton::clicked, this, [this]() { grade(2); });

    connect(m_newSpin, &QSpinBox::valueChanged, this, [this](int v) {
        if (!m_store || !m_store->isOpen())
            return;
        m_store->setDailyNewLimit(v);
        qInfo() << "[study] daily new limit ->" << v;
        reload();
    });
    connect(m_importBtn, &QPushButton::clicked, this, &StudyPage::importList);
    connect(m_manageBtn, &QPushButton::clicked, this, &StudyPage::manageMenu);
    connect(m_speakBtn, &QPushButton::clicked, this, &StudyPage::speakCurrent);
    connect(m_settingsBtn, &QPushButton::clicked, this, &StudyPage::settingsMenu);
    connect(m_bookCombo, &QComboBox::currentIndexChanged, this,
            [this](int i) { switchBook(i); });
    // Every shortcut lives in the shared Hotkeys registry so one dialog can
    // edit them all; the local fallback only matters when none was injected.
    if (m_hk) {
        m_hk->bind(this, QStringLiteral("import"), [this]() { importList(); });
        m_hk->bind(this, QStringLiteral("reveal"), [this]() {
            if (!m_revealed && m_index < m_queue.size())
                reveal();
        });
        m_hk->bind(this, QStringLiteral("speak"), [this]() { speakCurrent(); });
        connect(m_hk, &Hotkeys::changed, this, [this]() { applyRevealShortcut(QString()); });
    } else {
        auto* importSc = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_I), this);
        importSc->setContext(Qt::WidgetWithChildrenShortcut);
        connect(importSc, &QShortcut::activated, this, &StudyPage::importList);

        m_revealSc = new QShortcut(m_revealSeq, this);
        m_revealSc->setContext(Qt::WidgetWithChildrenShortcut);
        connect(m_revealSc, &QShortcut::activated, this, [this]() {
            if (!m_revealed && m_index < m_queue.size())
                reveal();
        });
    }

    if (m_hk) {
        m_hk->bind(this, QStringLiteral("grade1"), [this]() { grade(0); });
        m_hk->bind(this, QStringLiteral("grade2"), [this]() { grade(1); });
        m_hk->bind(this, QStringLiteral("grade3"), [this]() { grade(2); });
    } else {
        auto shortcut = [this](Qt::Key key, auto slot) {
            auto* sc = new QShortcut(QKeySequence(key), this);
            sc->setContext(Qt::WidgetWithChildrenShortcut);
            connect(sc, &QShortcut::activated, this, slot);
        };
        shortcut(Qt::Key_1, [this]() { grade(0); });
        shortcut(Qt::Key_2, [this]() { grade(1); });
        shortcut(Qt::Key_3, [this]() { grade(2); });
    }

    m_reminderTimer = new QTimer(this);
    m_reminderTimer->setInterval(60 * 1000);
    connect(m_reminderTimer, &QTimer::timeout, this, &StudyPage::checkReminder);
    m_reminderTimer->start();
    QTimer::singleShot(20 * 1000, this, &StudyPage::checkReminder);

    if (!m_store || !m_store->isOpen()) {
        showDone();
    } else {
        m_newSpin->setValue(m_store->dailyNewLimit());
        applyRevealShortcut(m_store->revealShortcut());
        Speaker::setVoice(m_store->voiceName());
        Speaker::setRate(m_store->voiceRate());
        refreshBooks();
    }
}

// The label is the single source of truth for what the key currently is, so
// both startup and a successful rebind go through here.
void StudyPage::applyRevealShortcut(const QString& seq) {
    QKeySequence candidate;
    if (m_hk)
        candidate = m_hk->sequence(QStringLiteral("reveal"));
    if (candidate.isEmpty())
        candidate = QKeySequence(seq.trimmed(), QKeySequence::PortableText);
    if (candidate.isEmpty())
        candidate = QKeySequence(Qt::Key_Space);
    const int key = candidate[0].key();
    if (key == Qt::Key_1 || key == Qt::Key_2 || key == Qt::Key_3)
        candidate = QKeySequence(Qt::Key_Space);
    m_revealSeq = candidate;
    if (m_revealSc)
        m_revealSc->setKey(m_revealSeq);
    m_hint->setText(QStringLiteral("按 %1 或点击卡片查看释义 · 1/2/3 评分")
                        .arg(Hotkeys::display(m_revealSeq)));
}


void StudyPage::changeRevealShortcut() {
    if (!m_hk)
        return;
    HotkeysDialog dlg(m_hk, this);
    dlg.exec();
    applyRevealShortcut(QString());
    m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
    m_importInfo->setText(QStringLiteral("「查看释义」当前为 %1（其他快捷键也已同步）")
                              .arg(Hotkeys::display(m_revealSeq)));
    setFocus();
}

namespace {
// Small modal calendar grid: checked-in days are filled, today is outlined.
class CheckinDialog : public QDialog {
public:
    CheckinDialog(const QStringList& days, int streak, QWidget* parent = nullptr)
        : QDialog(parent) {
        setWindowTitle(QStringLiteral("打卡日历"));
        setModal(true);
        auto* lay = new QVBoxLayout(this);
        lay->setContentsMargins(20, 16, 20, 16);
        lay->setSpacing(12);

        auto* title = new QLabel(QStringLiteral("连续打卡 %1 天 · 累计 %2 天")
                                     .arg(streak)
                                     .arg(days.size()),
                                 this);
        title->setAlignment(Qt::AlignCenter);
        title->setObjectName(QStringLiteral("doneLabel"));
        lay->addWidget(title);

        const QSet<QString> set(days.begin(), days.end());
        const QDate today = QDate::currentDate();
        QGridLayout* grid = nullptr;

        for (int back = 1; back >= 0; --back) {
            const QDate month = today.addMonths(-back);
            auto* head = new QLabel(month.toString(QStringLiteral("yyyy 年 M 月")), this);
            head->setObjectName(QStringLiteral("headLine"));
            lay->addWidget(head);

            grid = new QGridLayout;
            grid->setSpacing(4);
            static const char* kWeek[] = {"一", "二", "三", "四", "五", "六", "日"};
            for (int i = 0; i < 7; ++i) {
                auto* w = new QLabel(QString::fromUtf8(kWeek[i]), this);
                w->setAlignment(Qt::AlignCenter);
                w->setObjectName(QStringLiteral("cardHint"));
                grid->addWidget(w, 0, i);
            }
            const QDate first(month.year(), month.month(), 1);
            const int offset = (first.dayOfWeek() + 6) % 7; // Monday-first
            const int total = month.daysInMonth();
            for (int d = 1; d <= total; ++d) {
                const QDate date(month.year(), month.month(), d);
                const bool hit = set.contains(date.toString(Qt::ISODate));
                const bool isToday = date == today;
                auto* cell = new QLabel(QString::number(d), this);
                cell->setAlignment(Qt::AlignCenter);
                cell->setFixedSize(34, 30);
                QString bg = QStringLiteral("transparent");
                QString color = QStringLiteral("#aab0b8");
                QString border = QStringLiteral("1px solid transparent");
                if (hit) {
                    bg = QStringLiteral("#dcfce7");
                    color = QStringLiteral("#15803d");
                    border = QStringLiteral("1px solid #86efac");
                }
                if (isToday)
                    border = QStringLiteral("2px solid #3b82f6");
                cell->setStyleSheet(QStringLiteral(
                                        "background:%1; color:%2; border:%3; border-radius:6px;")
                                        .arg(bg, color, border));
                grid->addWidget(cell, 1 + (offset + d - 1) / 7, (offset + d - 1) % 7);
            }
            lay->addLayout(grid);
        }

        auto* close = new QPushButton(QStringLiteral("关闭"), this);
        close->setObjectName(QStringLiteral("miniBtn"));
        connect(close, &QPushButton::clicked, this, &QDialog::accept);
        lay->addWidget(close, 0, Qt::AlignHCenter);
    }
};
} // namespace

void StudyPage::settingsMenu() {
    if (!m_store || !m_store->isOpen())
        return;
    const bool beepOn = m_store->beepEnabled();
    QMenu menu(this);
    QAction* beepAct = menu.addAction(beepOn ? QStringLiteral("提示音：开")
                                             : QStringLiteral("提示音：关"));
    QAction* keyAct = menu.addAction(QStringLiteral("快捷键设置…"));
    QAction* voiceAct = menu.addAction(QStringLiteral("发音音色与语速…"));
    menu.addSeparator();
    const QString reminder = m_store->reminderTime();
    QAction* remAct = menu.addAction(
        reminder.isEmpty() ? QStringLiteral("每日提醒：关")
                           : QStringLiteral("每日提醒：%1（点击修改）").arg(reminder));
    QAction* calAct = menu.addAction(QStringLiteral("打卡日历…"));
    QAction* wrongAct = menu.addAction(QStringLiteral("导出错词本…"));
    menu.addSeparator();
    QAction* expAct = menu.addAction(QStringLiteral("导出学习数据（备份）…"));
    QAction* impAct = menu.addAction(QStringLiteral("导入学习数据（恢复）…"));
    QAction* chosen = menu.exec(m_settingsBtn->mapToGlobal(QPoint(0, m_settingsBtn->height())));
    if (!chosen)
        return;
    if (chosen == beepAct)
        toggleBeep();
    else if (chosen == remAct)
        toggleReminder();
    else if (chosen == keyAct)
        changeRevealShortcut();
    else if (chosen == voiceAct)
        chooseVoice();
    else if (chosen == calAct)
        showCheckins();
    else if (chosen == wrongAct)
        exportWrongWords();
    else if (chosen == expAct)
        exportProgress();
    else if (chosen == impAct)
        importProgress();
}

void StudyPage::toggleBeep() {
    const bool on = !m_store->beepEnabled();
    m_store->setBeepEnabled(on);
    qInfo() << "[study] beep" << on;
    m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
    m_importInfo->setText(on ? QStringLiteral("提示音已开启") : QStringLiteral("提示音已关闭"));
    if (on)
        SoundFeedback::correct();
}

void StudyPage::chooseVoice() {
    const QStringList voices = Speaker::englishVoices();
    if (voices.isEmpty()) {
        m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_importInfo->setText(QStringLiteral("系统没有可用的英文语音，请先在 Windows 设置里安装语音包"));
        return;
    }
    QStringList items{QStringLiteral("系统默认")};
    items << voices;
    const QString current = m_store->voiceName();
    int index = 0;
    if (!current.isEmpty() && voices.contains(current))
        index = voices.indexOf(current) + 1;

    bool ok = false;
    const QString picked = QInputDialog::getItem(
        this, QStringLiteral("发音音色"), QStringLiteral("选择朗读单词的声音："), items, index,
        false, &ok);
    if (!ok)
        return;
    const QString name = (picked == items.first()) ? QString() : picked;
    m_store->setVoiceName(name);
    Speaker::setVoice(name);

    bool rateOk = false;
    const int rate = QInputDialog::getInt(
        this, QStringLiteral("语速"),
        QStringLiteral("朗读语速（-5 慢 … 0 正常 … 5 快）："), m_store->voiceRate(), -5, 5, 1,
        &rateOk);
    if (rateOk) {
        m_store->setVoiceRate(rate);
        Speaker::setRate(rate);
    }
    m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
    m_importInfo->setText(QStringLiteral("发音已设为 %1，语速 %2")
                              .arg(name.isEmpty() ? QStringLiteral("系统默认") : name)
                              .arg(m_store->voiceRate()));
    if (m_index < m_queue.size())
        Speaker::speak(m_queue.at(m_index).word);
}

void StudyPage::showCheckins() {
    CheckinDialog dlg(m_store->checkinDays(), m_store->streak(), this);
    dlg.exec();
    setFocus();
}

void StudyPage::toggleReminder() {
    const QString current = m_store->reminderTime();
    if (!current.isEmpty()) {
        m_store->setReminderTime(QString());
        m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
        m_importInfo->setText(QStringLiteral("每日提醒已关闭"));
        return;
    }
    bool ok = false;
    QString text = QInputDialog::getText(
        this, QStringLiteral("每日提醒"),
        QStringLiteral("每天几点提醒你背单词？（24 小时制，如 20:00；留空取消）"),
        QLineEdit::Normal, QStringLiteral("20:00"), &ok).trimmed();
    if (!ok)
        return;
    const QTime t = QTime::fromString(text, QStringLiteral("H:mm"));
    if (text.isEmpty()) {
        m_store->setReminderTime(QString());
        return;
    }
    if (!t.isValid()) {
        m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_importInfo->setText(QStringLiteral("时间格式不对，请按 20:00 这样填写"));
        return;
    }
    const QString hhmm = t.toString(QStringLiteral("HH:mm"));
    m_store->setReminderTime(hhmm);
    m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
    m_importInfo->setText(QStringLiteral("每天 %1 会提醒你背单词（需程序在运行）").arg(hhmm));
}

void StudyPage::checkReminder() {
    if (!m_store || !m_store->isOpen())
        return;
    const QString at = m_store->reminderTime();
    if (at.isEmpty())
        return;
    const QDate today = QDate::currentDate();
    const QString day = today.toString(Qt::ISODate);
    if (m_remindedDay == day || m_store->checkedInToday())
        return;
    const QTime target = QTime::fromString(at, QStringLiteral("HH:mm"));
    if (!target.isValid() || QTime::currentTime() < target)
        return;

    if (!m_tray) {
        m_tray = new QSystemTrayIcon(windowIcon(), this);
        m_tray->setToolTip(QStringLiteral("英语学习"));
        m_tray->show();
    }
    m_tray->showMessage(QStringLiteral("该背单词啦"),
                        QStringLiteral("今天的单词还没背，打开「背单词」开始吧。"),
                        QSystemTrayIcon::Information, 8000);
    m_remindedDay = day;
    qInfo() << "[study] daily reminder shown" << at;
    setFocus();
}

void StudyPage::exportWrongWords() {
    const QStringList words = m_store->wrongWords();
    if (words.isEmpty()) {
        m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
        m_importInfo->setText(QStringLiteral("当前词书还没有错词"));
        return;
    }
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出错词本"), QStringLiteral("错词本.txt"),
        QStringLiteral("文本文件 (*.txt)"));
    if (path.isEmpty())
        return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_importInfo->setText(QStringLiteral("导出失败：写不了文件"));
        return;
    }
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    for (const QString& w : words) {
        const WordEntry e = m_store->entryFor(w);
        out << w << '\t' << QString(e.translation).replace(QLatin1Char('\n'),
                                                          QStringLiteral("；"));
        const ExampleSentence ex = m_store->exampleFor(w);
        if (!ex.en.isEmpty())
            out << '\t' << ex.en << '\t' << ex.zh;
        out << '\n';
    }
    f.close();
    qInfo() << "[study] wrong words exported" << words.size();
    m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
    m_importInfo->setText(QStringLiteral("已导出 %1 个错词").arg(words.size()));
}

void StudyPage::exportProgress() {
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出学习数据（换电脑时导入即可恢复）"),
        QStringLiteral("英语学习备份.json"), QStringLiteral("JSON 备份 (*.json)"));
    if (path.isEmpty())
        return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_importInfo->setText(QStringLiteral("导出失败：写不了文件"));
        return;
    }
    f.write(QJsonDocument(m_store->exportProgress()).toJson(QJsonDocument::Indented));
    f.close();
    const int words = m_store->exportProgress().value(QStringLiteral("progress")).toArray().size();
    qInfo() << "[study] progress exported" << path;
    m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
    m_importInfo->setText(QStringLiteral("已导出学习数据（%1 个单词的进度）").arg(words));
}

void StudyPage::importProgress() {
    const auto ret = QMessageBox::question(
        this, QStringLiteral("导入学习数据"),
        QStringLiteral("导入会合并备份里的进度、词书和打卡记录（同名单词以备份为准）。继续吗？"));
    if (ret != QMessageBox::Yes)
        return;
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择备份文件"), QString(),
        QStringLiteral("JSON 备份 (*.json);;所有文件 (*.*)"));
    if (path.isEmpty())
        return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_importInfo->setText(QStringLiteral("打不开文件"));
        return;
    }
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_importInfo->setText(QStringLiteral("不是有效的备份文件"));
        return;
    }
    QString error;
    if (!m_store->importProgress(doc.object(), &error)) {
        m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_importInfo->setText(error);
        return;
    }
    m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
    m_importInfo->setText(QStringLiteral("学习数据已恢复"));
    m_newSpin->setValue(m_store->dailyNewLimit());
    applyRevealShortcut(m_store->revealShortcut());
    Speaker::setVoice(m_store->voiceName());
    Speaker::setRate(m_store->voiceRate());
    refreshBooks();
    reload();
    setFocus();
}

void StudyPage::refreshBooks() {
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
    m_switching = true;
    m_bookCombo->clear();
    m_bookCombo->addItem(label(QString()), QString());
    for (const QString& name : m_store->customBooks())
        m_bookCombo->addItem(label(name), name);
    m_bookCombo->setCurrentIndex(qMax(0, m_bookCombo->findData(active)));
    m_switching = false;
    m_manageBtn->setVisible(!active.isEmpty());
}

void StudyPage::switchBook(int index) {
    if (m_switching || !m_store || !m_store->isOpen() || index < 0)
        return;
    const QString name = m_bookCombo->itemData(index).toString();
    if (name == m_store->activeBook())
        return;
    m_store->setActiveBook(name);
    m_importInfo->clear();
    m_manageBtn->setVisible(!name.isEmpty());
    qInfo() << "[study] switch book ->" << (name.isEmpty() ? "四级词汇" : name);
    reload();
}

static bool readWordFile(const QString& path, QStringList* lines, QString* err) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        *err = QStringLiteral("打不开文件");
        return false;
    }
    const QByteArray data = f.readAll();
    QString text = QString::fromUtf8(data);
    if (text.contains(QChar::ReplacementCharacter))
        text = QString::fromLocal8Bit(data);
    *lines = text.split(QRegularExpression(QStringLiteral("[\r\n]+")));
    return true;
}

// Accept both "one word per line" files and spreadsheet-like exports such as
// "序号\t单词\t音标\t词性\t释义"; in the latter case take the English field.
static QStringList extractWords(const QStringList& lines) {
    static const QRegularExpression wordRx(QStringLiteral("^[A-Za-z][A-Za-z'\\-]*$"));
    static const QRegularExpression leadIndex(QStringLiteral("^\\d+\\s*[.、)]?\\s+"));
    QStringList out;
    for (QString line : lines) {
        line.remove(QChar::ByteOrderMark);
        line = line.trimmed();
        if (line.isEmpty())
            continue;
        if (line.contains(QLatin1Char('\t'))) {
            const QStringList fields = line.split(QLatin1Char('\t'), Qt::SkipEmptyParts);
            for (const QString& f : fields) {
                const QString t = f.trimmed();
                if (wordRx.match(t).hasMatch()) {
                    out.append(t);
                    break;
                }
            }
            continue;
        }
        line.remove(leadIndex);
        out.append(line.trimmed());
    }
    return out;
}

BookImportResult StudyPage::importBookWithDialogs(QWidget* parent, StudyStore* store) {
    BookImportResult r;
    if (!store || !store->isOpen()) {
        r.error = QStringLiteral("词库未打开");
        return r;
    }
    const QString path = QFileDialog::getOpenFileName(
        parent, QStringLiteral("选择词单（txt：每行一个单词，或 序号/Tab/单词/音标/词性/释义 表格）"), QString(),
        QStringLiteral("文本文件 (*.txt);;所有文件 (*.*)"));
    if (path.isEmpty())
        return r;

    bool ok = false;
    const QString name =
        QInputDialog::getText(parent, QStringLiteral("词书名称"),
                              QStringLiteral("给这本词书起个名字（同名会覆盖）："),
                              QLineEdit::Normal, QFileInfo(path).completeBaseName(), &ok)
            .trimmed();
    if (!ok || name.isEmpty())
        return r;
    if (name == QStringLiteral("四级词汇")) {
        r.error = QStringLiteral("这个名字是内置词书保留的，换一个");
        return r;
    }

    QStringList lines;
    if (!readWordFile(path, &lines, &r.error))
        return r;
    const QStringList words = extractWords(lines);

    int found = 0, skipped = 0;
    if (!store->importCustomBook(name, words, &found, &skipped)) {
        r.error = QStringLiteral("导入失败");
        return r;
    }
    qInfo() << "[study] imported from" << path << "as" << name << "found" << found
            << "skipped" << skipped;

    if (found == 0) {
        store->removeCustomBook(name);
        r.error = QStringLiteral("没有可用的单词（词典未收录 %1 个）").arg(skipped);
        return r;
    }
    store->setActiveBook(name);
    r.ok = true;
    r.name = name;
    r.found = found;
    r.skipped = skipped;
    return r;
}

void StudyPage::importList() {
    if (!m_store || !m_store->isOpen())
        return;
    const BookImportResult r = importBookWithDialogs(this, m_store);
    refreshBooks();
    if (!r.ok) {
        if (r.error.isEmpty())
            return; // dialog cancelled
        m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_importInfo->setText(r.error);
        return;
    }
    m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
    QString msg = QStringLiteral("已导入「%1」：%2 个单词").arg(r.name).arg(r.found);
    if (r.skipped > 0)
        msg += QStringLiteral("，跳过 %1 个（词典未收录或重复）").arg(r.skipped);
    m_importInfo->setText(msg);
    reload();
}

void StudyPage::manageMenu() {
    if (!m_store || !m_store->isOpen() || m_store->activeBook().isEmpty())
        return;
    QMenu menu(this);
    QAction* ren = menu.addAction(QStringLiteral("重命名词书…"));
    QAction* exp = menu.addAction(QStringLiteral("导出为 txt…"));
    QAction* mrg = menu.addAction(QStringLiteral("合并导入词单…"));
    menu.addSeparator();
    QAction* del = menu.addAction(QStringLiteral("删除词书"));
    QAction* chosen = menu.exec(m_manageBtn->mapToGlobal(QPoint(0, m_manageBtn->height())));
    if (!chosen)
        return;
    if (chosen == ren)
        renameBook();
    else if (chosen == exp)
        exportBook();
    else if (chosen == mrg)
        mergeBook();
    else if (chosen == del)
        deleteBook();
}

void StudyPage::renameBook() {
    const QString oldName = m_store->activeBook();
    if (oldName.isEmpty())
        return;
    bool ok = false;
    const QString name = QInputDialog::getText(
                             this, QStringLiteral("重命名词书"),
                             QStringLiteral("新名称："), QLineEdit::Normal, oldName, &ok)
                             .trimmed();
    if (!ok || name.isEmpty() || name == oldName)
        return;
    if (name == QStringLiteral("四级词汇") || !m_store->renameCustomBook(oldName, name)) {
        m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_importInfo->setText(QStringLiteral("重命名失败：名字已被占用或无效"));
        return;
    }
    m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
    m_importInfo->setText(QStringLiteral("已改名为「%1」").arg(name));
    refreshBooks();
    reload();
}

void StudyPage::exportBook() {
    const QString name = m_store->activeBook();
    if (name.isEmpty())
        return;
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出词书"), name + QStringLiteral(".txt"),
        QStringLiteral("文本文件 (*.txt)"));
    if (path.isEmpty())
        return;
    const QStringList words = m_store->customBookWords(name);
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_importInfo->setText(QStringLiteral("导出失败：写不了文件"));
        return;
    }
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    for (const QString& w : words)
        out << w << '\n';
    f.close();
    m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
    m_importInfo->setText(QStringLiteral("已导出 %1 个单词").arg(words.size()));
}

void StudyPage::mergeBook() {
    const QString name = m_store->activeBook();
    if (name.isEmpty())
        return;
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("选择要合并的词单（txt：每行一个单词，或表格）"), QString(),
        QStringLiteral("文本文件 (*.txt);;所有文件 (*.*)"));
    if (path.isEmpty())
        return;
    QString err;
    QStringList lines;
    if (!readWordFile(path, &lines, &err)) {
        m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_importInfo->setText(err);
        return;
    }
    int found = 0, skipped = 0;
    if (!m_store->mergeCustomBook(name, extractWords(lines), &found, &skipped)) {
        m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_importInfo->setText(QStringLiteral("合并失败"));
        return;
    }
    m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
    QString msg = QStringLiteral("已向「%1」合并 %2 个单词").arg(name).arg(found);
    if (skipped > 0)
        msg += QStringLiteral("，跳过 %1 个（重复或词典未收录）").arg(skipped);
    m_importInfo->setText(msg);
    refreshBooks();
    reload();
}

void StudyPage::speakCurrent() {
    if (m_index < m_queue.size()) {
        if (!Speaker::speak(m_queue.at(m_index).word)) {
            m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
            m_importInfo->setText(QStringLiteral("系统没有可用的英文语音"));
        }
    }
}

void StudyPage::deleteBook() {
    if (!m_store || !m_store->isOpen())
        return;
    const QString name = m_store->activeBook();
    if (name.isEmpty())
        return;
    const auto ret = QMessageBox::question(
        this, QStringLiteral("删除词书"),
        QStringLiteral("确定删除词书「%1」？\n只删除导入的单词，学习进度会保留。").arg(name));
    if (ret != QMessageBox::Yes)
        return;
    if (!m_store->removeCustomBook(name)) {
        m_importInfo->setStyleSheet(QStringLiteral("color:#dc2626;"));
        m_importInfo->setText(QStringLiteral("删除失败"));
        return;
    }
    m_importInfo->setStyleSheet(QStringLiteral("color:#8a8f99;"));
    m_importInfo->setText(QStringLiteral("已删除词书「%1」").arg(name));
    refreshBooks();
    reload();
}

void StudyPage::activate() {
    setFocus();
    if (!m_store || !m_store->isOpen()) {
        showDone();
        return;
    }
    if (m_index >= m_queue.size())
        reload();
    else
        showCurrent();
}

bool StudyPage::eventFilter(QObject* watched, QEvent* event) {
    if (watched == m_card && event->type() == QEvent::MouseButtonRelease) {
        if (!m_revealed && m_index < m_queue.size())
            reveal();
        return false;
    }
    return QWidget::eventFilter(watched, event);
}

void StudyPage::reload() {
    m_queue = m_store->buildQueue();
    m_index = 0;
    m_revealed = false;
    m_fails.clear();
    m_fuzzyRequeued.clear();
    m_knownRequeued.clear();
    qInfo() << "[study] reload, queue size" << m_queue.size();
    updateHeader();
    if (m_queue.isEmpty())
        showDone();
    else
        showCurrent();
}

void StudyPage::updateHeader() {
    if (!m_store)
        return;
    const QString book = m_store->activeBook();
    const QString scope =
        book.isEmpty() ? QStringLiteral("四级词汇") : QStringLiteral("词书·%1").arg(book);
    const int streak = m_store->streak();
    m_head->setText(QStringLiteral("%1 · 今日新学 %2/%3 · 待复习 %4 · 连续 %5 天")
                        .arg(scope)
                        .arg(m_store->introducedToday())
                        .arg(m_store->dailyNewLimit())
                        .arg(m_store->dueReviewCount())
                        .arg(streak));
}

void StudyPage::showCurrent() {
    if (m_index >= m_queue.size()) {
        showDone();
        return;
    }
    const WordEntry& e = m_queue.at(m_index);
    m_done->hide();
    m_card->show();
    m_btnRow->show();
    m_word->setText(e.word);
    m_phon->setText(e.phonetic.isEmpty()
                        ? QString()
                        : QStringLiteral("[%1]").arg(e.phonetic));
    m_phon->setVisible(!e.phonetic.isEmpty());
    m_meaning->setText(e.translation);
    m_meaning->hide();
    m_usage->clear();
    m_usage->hide();
    m_hint->show();
    m_revealed = false;
    updateHeader();
}

void StudyPage::reveal() {
    m_revealed = true;
    if (m_index >= m_queue.size())
        return;
    const WordEntry& e = m_queue.at(m_index);
    qInfo() << "[study] reveal" << e.word;
    m_meaning->show();

    QStringList blocks;
    const QString forms = StudyStore::describeExchange(e.exchange);
    if (!forms.isEmpty())
        blocks << QStringLiteral("<span style='color:#8a8f99;'>变形</span>　%1").arg(forms);
    const ExampleSentence ex = m_store->exampleFor(e.word);
    if (!ex.en.isEmpty()) {
        blocks << QStringLiteral("<span style='color:#8a8f99;'>例句</span>　%1<br>"
                                 "<span style='color:#5b6470;'>%2</span>")
                      .arg(ex.en.toHtmlEscaped(), ex.zh.toHtmlEscaped());
    }
    m_usage->setText(blocks.join(QStringLiteral("<br>")));
    m_usage->setVisible(!blocks.isEmpty());

    m_hint->hide();
    for (QPushButton* b : {m_unknown, m_fuzzy, m_known})
        b->setEnabled(true);
}

void StudyPage::requeueLater(const WordEntry& e, int gap) {
    // spaced retest: put the card a few positions after the current one so it
    // does not come back on the very next card
    const int slot = qMin(m_index + 1 + gap, m_queue.size());
    m_queue.insert(slot, e);
    qInfo() << "[study] requeue" << e.word << "after" << gap << "cards";
}

void StudyPage::grade(int g) {
    if (m_index >= m_queue.size())
        return;
    const WordEntry e = m_queue.at(m_index);
    const int fails = m_fails.value(e.word, 0);
    // words with a bad history come back later than clean ones
    const int extra = qMin(6, m_store->historyWrong(e.word) * 2);

    if (g == 0 && fails < 2) {
        m_store->grade(e.word, 0);
        m_fails[e.word] = fails + 1;
        requeueLater(e, 4 + fails * 3 + extra);
    } else if (g == 0) {
        m_store->grade(e.word, 1); // repeated failure -> due tomorrow
    } else if (g == 1) {
        m_store->grade(e.word, 1);
        // fuzzy words get one extra spaced retest in the same session
        if (!m_fuzzyRequeued.contains(e.word)) {
            m_fuzzyRequeued.insert(e.word);
            requeueLater(e, 6 + extra);
        }
    } else {
        m_store->grade(e.word, 2);
        // even a confident "know" gets one spaced check in this session
        if (!m_knownRequeued.contains(e.word)) {
            m_knownRequeued.insert(e.word);
            requeueLater(e, 10 + extra);
        }
    }

    ++m_index;
    m_revealed = false;
    if (g == 0)
        beep(false);
    else if (g == 2)
        beep(true);
    if (m_index >= m_queue.size()) {
        m_store->recordCheckin();
        showDone();
    } else
        showCurrent();
}

void StudyPage::beep(bool correct) {
    if (m_store && !m_store->beepEnabled())
        return;
    if (correct)
        SoundFeedback::correct();
    else
        SoundFeedback::wrong();
}

void StudyPage::showDone() {
    m_card->hide();
    m_btnRow->hide();
    m_done->show();
    m_usage->hide();
    if (!m_store || !m_store->isOpen())
        m_done->setText(QStringLiteral("词库未找到，单词功能不可用"));
    else {
        const int streak = m_store->streak();
        m_done->setText(QStringLiteral("今日任务已完成 🎉\n连续学习 %1 天，明天再来复习；想多练可以去「测验」")
                            .arg(streak));
    }
    updateHeader();
}
