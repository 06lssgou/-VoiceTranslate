#include "Hotkeys.h"

#include "StudyStore.h"

#include <QAbstractNativeEventFilter>
#include <QApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QShortcut>
#include <QWidget>

// Press/release semantics (hold to talk) cannot use QShortcut, which only
// fires on press. A single key such as Space must also stay typable inside
// the focused editor, so the filter asks the owner whether the key is free.
class HoldFilter : public QObject {
public:
    HoldFilter(QWidget* ctx, Qt::Key key, Qt::KeyboardModifiers mods,
               std::function<bool()> allow, std::function<void()> press,
               std::function<void()> release)
        : QObject(ctx), m_ctx(ctx), m_key(key), m_mods(mods), m_allow(std::move(allow)),
          m_press(std::move(press)), m_release(std::move(release)) {
        qApp->installEventFilter(this);
    }

    void setKey(Qt::Key key, Qt::KeyboardModifiers mods) {
        m_key = key;
        m_mods = mods;
        m_held = false;
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() != QEvent::KeyPress && event->type() != QEvent::KeyRelease)
            return false;
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() != m_key || (ke->modifiers() & ~Qt::KeypadModifier) != m_mods)
            return false;
        if (!m_ctx || !m_ctx->isVisible())
            return false;
        // Only when the focus is inside our page.
        auto* w = qobject_cast<QWidget*>(watched);
        if (m_ctx != w && !m_ctx->isAncestorOf(w))
            return false;
        if (event->type() == QEvent::KeyPress) {
            if (!m_allow || !m_allow())
                return false;
            if (m_held)
                return true; // ignore auto-repeat
            m_held = true;
            if (m_press)
                m_press();
            return true;
        }
        if (!m_held)
            return false;
        m_held = false;
        if (m_release)
            m_release();
        return true;
    }

private:
    QWidget* m_ctx = nullptr;
    Qt::Key m_key = Qt::Key_unknown;
    Qt::KeyboardModifiers m_mods = Qt::NoModifier;
    std::function<bool()> m_allow;
    std::function<void()> m_press;
    std::function<void()> m_release;
    bool m_held = false;
};

Hotkeys::Hotkeys(StudyStore* store, QObject* parent) : QObject(parent), m_store(store) {}

const QVector<HotkeySpec>& Hotkeys::specs() {
    static const QVector<HotkeySpec> kSpecs = {
        { "mic", "按住说话（按住录音，松开识别）", "Space", "translate" },
        { "translate", "翻译", "Ctrl+Return", "translate" },
        { "reveal", "背单词：显示释义", "Space", "study" },
        { "speak", "背单词：朗读单词", "Ctrl+D", "study" },
        { "dict_replay", "听写：重播读音", "Ctrl+R", "listen" },
        { "dict_next", "听写：提交并下一个", "Ctrl+Enter", "listen" },
        { "list_next", "听力：下一段", "Ctrl+J", "listen" },
        { "import", "导入词书", "Ctrl+I", "study" },
        { "grade1", "背单词：不认识", "1", "study" },
        { "grade2", "背单词：模糊", "2", "study" },
        { "grade3", "背单词：认识", "3", "study" },
        { "opt1", "测验：选 A / 拼写时定位输入框", "A", "quiz" },
        { "opt2", "测验：选 B", "B", "quiz" },
        { "opt3", "测验：选 C", "C", "quiz" },
        { "opt4", "测验：选 D", "D", "quiz" },
        { "tab1", "切到「翻译」", "Ctrl+1", "app" },
        { "tab2", "切到「背单词」", "Ctrl+2", "app" },
        { "tab3", "切到「测验」", "Ctrl+3", "app" },
        { "tab4", "切到「短句翻译」", "Ctrl+4", "app" },
        { "tab5", "切到「听写·听力」", "Ctrl+5", "app" },
        { "tab6", "切到「词汇量」", "Ctrl+6", "app" },
        { "hk", "打开快捷键设置", "Ctrl+K", "app" },
        { "take", "全局取词翻译", "Ctrl+Alt+X", "global" },
    };
    return kSpecs;
}

QString Hotkeys::display(const QKeySequence& seq) {
    if (seq.isEmpty())
        return QStringLiteral("未设置");
    const QString out = seq.toString(QKeySequence::NativeText);
    if (out.compare(QStringLiteral("Space"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("空格");
    if (out.compare(QStringLiteral("Return"), Qt::CaseInsensitive) == 0 ||
        out.compare(QStringLiteral("Enter"), Qt::CaseInsensitive) == 0)
        return QStringLiteral("回车");
    return out;
}

QKeySequence Hotkeys::sequence(const QString& action) const {
    for (const HotkeySpec& s : specs()) {
        if (qstrcmp(s.action, action.toUtf8().constData()) == 0) {
            const QString stored = m_store ? m_store->hotkey(s.action, QString::fromLatin1(s.fallback))
                                           : QString::fromLatin1(s.fallback);
            return QKeySequence(stored);
        }
    }
    return {};
}

void Hotkeys::bind(QWidget* ctx, const QString& action, std::function<void()> fn) {
    if (!ctx || !fn)
        return;
    Binding b;
    b.ctx = ctx;
    b.action = action;
    b.fn = std::move(fn);
    m_bindings.append(b);
    auto* sc = new QShortcut(sequence(action), ctx);
    sc->setContext(Qt::WidgetWithChildrenShortcut);
    connect(sc, &QShortcut::activated, this, [this, idx = m_bindings.size() - 1]() {
        m_bindings.at(idx).fn();
    });
    m_bindings.last().sc = sc;
}

void Hotkeys::hold(QWidget* ctx, const QString& action, std::function<bool()> allow,
                   std::function<void()> onPress, std::function<void()> onRelease) {
    if (!ctx || !onPress || !onRelease)
        return;
    const QKeySequence seq = sequence(action);
    if (seq.isEmpty())
        return;
    const QKeyCombination comb = seq[0];
    HoldBinding h;
    h.ctx = ctx;
    h.action = action;
    h.allow = std::move(allow);
    h.press = std::move(onPress);
    h.release = std::move(onRelease);
    h.filter = new HoldFilter(ctx, static_cast<Qt::Key>(comb.key()), comb.keyboardModifiers(),
                              h.allow, h.press, h.release);
    m_holds.append(h);
}

void Hotkeys::rebindAll() {
    for (Binding& b : m_bindings) {
        if (!b.sc)
            continue;
        const QKeySequence seq = sequence(b.action);
        if (!seq.isEmpty())
            b.sc->setKey(seq);
    }
    for (HoldBinding& h : m_holds) {
        const QKeySequence seq = sequence(h.action);
        if (seq.isEmpty() || !h.filter)
            continue;
        const QKeyCombination comb = seq[0];
        h.filter->setKey(static_cast<Qt::Key>(comb.key()), comb.keyboardModifiers());
    }
    emit changed();
}
