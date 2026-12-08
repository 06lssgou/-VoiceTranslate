#pragma once

#include <QDialog>
#include <QHash>

class Hotkeys;
class QKeySequenceEdit;

// One dialog for every configurable shortcut (翻译 / 背单词 / 听写·听力 / 全局).
class HotkeysDialog : public QDialog {
    Q_OBJECT
public:
    explicit HotkeysDialog(Hotkeys* hk, QWidget* parent = nullptr);

private:
    void restoreDefaults();
    bool apply();

    Hotkeys* m_hk = nullptr;
    QHash<QString, QKeySequenceEdit*> m_edits;
};
