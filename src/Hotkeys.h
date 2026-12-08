#pragma once

#include <QKeySequence>
#include <QObject>
#include <QVector>

#include <functional>

class QShortcut;
class HoldFilter;
class StudyStore;
class QWidget;

// One configurable action. `action` is the settings key suffix,
// `fallback` the default sequence used when nothing was stored yet.
struct HotkeySpec {
    const char* action;
    const char* label;
    const char* fallback;
    const char* scope; // "translate" | "study" | "listen" | "app" | "global"
};

// Central shortcut registry: sequences live in the progress db (settings
// table), so every binding survives restarts and can be edited in one dialog.
class Hotkeys : public QObject {
    Q_OBJECT
public:
    explicit Hotkeys(StudyStore* store, QObject* parent = nullptr);

    static const QVector<HotkeySpec>& specs();
    static QString display(const QKeySequence& seq); // 空格 / Ctrl+Enter …

    QKeySequence sequence(const QString& action) const;
    StudyStore* store() const { return m_store; }

    // Bind `action` to `ctx`; the shortcut is only active while `ctx` has
    // focus, so the same key can serve different pages.
    void bind(QWidget* ctx, const QString& action, std::function<void()> fn);

    // Press/release binding for hold-to-talk. `allow` returns false when the
    // key must reach the focused editor instead (e.g. typing a space).
    void hold(QWidget* ctx, const QString& action, std::function<bool()> allow,
              std::function<void()> onPress, std::function<void()> onRelease);

    void rebindAll(); // apply edited sequences

signals:
    void changed();

private:
    struct Binding {
        QWidget* ctx = nullptr;
        QString action;
        std::function<void()> fn;
        QShortcut* sc = nullptr;
    };
    struct HoldBinding {
        QWidget* ctx = nullptr;
        QString action;
        std::function<bool()> allow;
        std::function<void()> press;
        std::function<void()> release;
        HoldFilter* filter = nullptr;
    };

    StudyStore* m_store = nullptr;
    QVector<Binding> m_bindings;
    QVector<HoldBinding> m_holds;
};
