#include "HotkeysDialog.h"

#include "Hotkeys.h"
#include "StudyStore.h"

#include <QFormLayout>
#include <QGroupBox>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

namespace {
struct Group {
    const char* scope;
    const char* title;
};
} // namespace

HotkeysDialog::HotkeysDialog(Hotkeys* hk, QWidget* parent)
    : QDialog(parent), m_hk(hk) {
    setWindowTitle(QStringLiteral("快捷键设置"));
    setMinimumSize(520, 560);
    setModal(true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(20, 16, 20, 14);
    root->setSpacing(12);

    auto* tip = new QLabel(
        QStringLiteral("点击输入框后按下新按键即可修改，改完点「保存」立刻生效，不用重启。\n"
                       "「按住说话」是按住录音、松开识别；输入框里已有文字时空格照常打字。"),
        this);
    tip->setObjectName(QStringLiteral("dialogTip"));
    tip->setWordWrap(true);
    root->addWidget(tip);

    static const Group kGroups[] = {
        { "translate", "翻译" }, { "study", "背单词" }, { "quiz", "测验" },
        { "listen", "听写 · 听力" }, { "app", "页面切换" },
        { "global", "全局（其他软件里也能用）" },
    };

    auto* scroller = new QScrollArea(this);
    scroller->setObjectName(QStringLiteral("hkScroll"));
    scroller->setWidgetResizable(true);
    scroller->setFrameShape(QFrame::NoFrame);
    auto* body = new QWidget(scroller);
    auto* bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 6, 0);
    bodyLayout->setSpacing(12);

    for (const Group& g : kGroups) {
        QVector<QKeySequenceEdit*> rows;
        for (const HotkeySpec& s : Hotkeys::specs()) {
            if (qstrcmp(s.scope, g.scope) != 0)
                continue;
            auto* edit = new QKeySequenceEdit(m_hk ? m_hk->sequence(QString::fromLatin1(s.action))
                                                   : QKeySequence(),
                                              this);
            edit->setObjectName(QStringLiteral("hkEdit"));
            edit->setClearButtonEnabled(false);
            m_edits.insert(QString::fromLatin1(s.action), edit);
            rows.append(edit);
        }
        if (rows.isEmpty())
            continue;
        auto* box = new QGroupBox(QString::fromUtf8(g.title), body);
        box->setObjectName(QStringLiteral("hkGroup"));
        auto* form = new QFormLayout(box);
        form->setContentsMargins(14, 10, 14, 12);
        form->setHorizontalSpacing(14);
        form->setVerticalSpacing(10);
        for (const HotkeySpec& s : Hotkeys::specs()) {
            if (qstrcmp(s.scope, g.scope) != 0)
                continue;
            form->addRow(QStringLiteral("%1").arg(QString::fromUtf8(s.label)),
                         m_edits.value(QString::fromLatin1(s.action)));
        }
        bodyLayout->addWidget(box);
    }
    bodyLayout->addStretch();
    scroller->setWidget(body);
    root->addWidget(scroller, 1);

    auto* row = new QHBoxLayout;
    row->setSpacing(10);
    auto* reset = new QPushButton(QStringLiteral("恢复默认"), this);
    reset->setObjectName(QStringLiteral("miniBtn"));
    auto* cancel = new QPushButton(QStringLiteral("取消"), this);
    cancel->setObjectName(QStringLiteral("miniBtn"));
    auto* save = new QPushButton(QStringLiteral("保存"), this);
    save->setObjectName(QStringLiteral("translateBtn"));
    save->setDefault(true);
    row->addWidget(reset);
    row->addStretch();
    row->addWidget(cancel);
    row->addWidget(save);
    root->addLayout(row);

    connect(reset, &QPushButton::clicked, this, &HotkeysDialog::restoreDefaults);
    connect(save, &QPushButton::clicked, this, [this]() {
        if (apply())
            accept();
    });
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
}

void HotkeysDialog::restoreDefaults() {
    for (const HotkeySpec& s : Hotkeys::specs()) {
        if (auto* edit = m_edits.value(QString::fromLatin1(s.action)))
            edit->setKeySequence(QKeySequence(QString::fromLatin1(s.fallback)));
    }
}

bool HotkeysDialog::apply() {
    StudyStore* store = m_hk ? m_hk->store() : nullptr;
    if (!store)
        return false;

    // Same key may serve different pages, but not two actions on one page.
    QHash<QString, QString> taken;
    for (const HotkeySpec& s : Hotkeys::specs()) {
        const QString action = QString::fromLatin1(s.action);
        auto* edit = m_edits.value(action);
        if (!edit)
            continue;
        const QKeySequence seq = edit->keySequence();
        if (seq.isEmpty())
            continue;
        if (qstrcmp(s.scope, "global") == 0 && seq[0].keyboardModifiers() == Qt::NoModifier) {
            QMessageBox::warning(
                this, QStringLiteral("需要修饰键"),
                QStringLiteral("「%1」会注册成系统级热键，必须带 Ctrl / Alt / Win，"
                               "否则那个键在所有软件里都会失灵。")
                    .arg(QString::fromUtf8(s.label)));
            return false;
        }
        const QString key = QString::fromLatin1("%1|%2").arg(QString::fromLatin1(s.scope),
                                                            seq.toString(QKeySequence::PortableText));
        if (taken.contains(key)) {
            auto* box = static_cast<QGroupBox*>(edit->parent());
            QMessageBox::warning(this, QStringLiteral("快捷键冲突"),
                                 QStringLiteral("「%1」和「%2」用了同一个键，请改一个。")
                                     .arg(taken.value(key), QString::fromUtf8(s.label)));
            box->setFocus();
            return false;
        }
        taken.insert(key, QString::fromUtf8(s.label));
    }

    for (const HotkeySpec& s : Hotkeys::specs()) {
        const QString action = QString::fromLatin1(s.action);
        auto* edit = m_edits.value(action);
        if (!edit)
            continue;
        QString portable = edit->keySequence().toString(QKeySequence::PortableText);
        if (portable.isEmpty())
            portable = QString::fromLatin1(s.fallback);
        store->setHotkey(action, portable);
        if (action == QLatin1String("reveal"))
            store->setRevealShortcut(portable); // older builds stored it here
    }
    m_hk->rebindAll();
    return true;
}
