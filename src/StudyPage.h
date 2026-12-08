#pragma once

#include <QHash>
#include <QKeySequence>
#include <QSet>
#include <QWidget>

#include "StudyStore.h"

class QComboBox;
class QSystemTrayIcon;
class QTimer;
class Hotkeys;
class QFrame;
class QLabel;
class QPushButton;
class QSpinBox;

struct BookImportResult {
    bool ok = false;
    QString name;
    int found = 0;
    int skipped = 0;
    QString error; // empty when the user cancelled
};

// Word card + spaced-repetition grading (认识 / 模糊 / 不认识).
class StudyPage : public QWidget {
    Q_OBJECT
public:
    explicit StudyPage(StudyStore* store, Hotkeys* hk, QWidget* parent = nullptr);

    // Shared by the study and quiz pages: pick a txt file, name the book,
    // import it and make it the active book.
    static BookImportResult importBookWithDialogs(QWidget* parent, StudyStore* store);

    void activate();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void reload();
    void showCurrent();
    void reveal();
    void grade(int g);
    void beep(bool correct);
    void requeueLater(const WordEntry& e, int gap);
    void updateHeader();
    void showDone();
    void importList();
    void deleteBook();
    void renameBook();
    void exportBook();
    void mergeBook();
    void manageMenu();
    void speakCurrent();
    void refreshBooks();
    void switchBook(int index);
    void applyRevealShortcut(const QString& seq);
    void changeRevealShortcut();
    void settingsMenu();
    void chooseVoice();
    void toggleBeep();
    void exportProgress();
    void importProgress();
    void exportWrongWords();
    void showCheckins();
    void toggleReminder();
    void checkReminder();

    StudyStore* m_store = nullptr;
    Hotkeys* m_hk = nullptr;
    QVector<WordEntry> m_queue;
    int m_index = 0;
    bool m_revealed = false;
    QHash<QString, int> m_fails;
    QSet<QString> m_fuzzyRequeued;
    QSet<QString> m_knownRequeued;

    QLabel* m_head = nullptr;
    QSpinBox* m_newSpin = nullptr;
    QComboBox* m_bookCombo = nullptr;
    QPushButton* m_importBtn = nullptr;
    QPushButton* m_manageBtn = nullptr;
    QPushButton* m_speakBtn = nullptr;
    QPushButton* m_settingsBtn = nullptr;
    QLabel* m_importInfo = nullptr;
    bool m_switching = false;
    QShortcut* m_revealSc = nullptr;
    QTimer* m_reminderTimer = nullptr;
    QSystemTrayIcon* m_tray = nullptr;
    QString m_remindedDay;
    QKeySequence m_revealSeq { Qt::Key_Space };
    QFrame* m_card = nullptr;
    QLabel* m_word = nullptr;
    QLabel* m_phon = nullptr;
    QLabel* m_meaning = nullptr;
    QLabel* m_usage = nullptr;
    QLabel* m_hint = nullptr;
    QLabel* m_done = nullptr;
    QWidget* m_btnRow = nullptr;
    QPushButton* m_unknown = nullptr;
    QPushButton* m_fuzzy = nullptr;
    QPushButton* m_known = nullptr;
};
