#pragma once

#include <QHash>
#include <QJsonObject>
#include <QPair>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>
#include <QVector>

struct WordEntry {
    QString word;
    QString phonetic;
    QString translation;
    QString exchange; // ECDICT word forms, e.g. "p:went/d:gone/i:going"
    bool isNew = false;
};

struct ExampleSentence {
    QString en;
    QString zh;
};

// Word book + learning progress + quiz data.
// Word list (CET-4 ∪ 高中, ordered by exam frequency) lives in ecdict.db;
// per-user progress lives in a separate writable SQLite db.
class StudyStore {
public:
    ~StudyStore();

    bool open(const QString& dictPath, const QString& progressPath);
    bool isOpen() const { return m_open; }

    // Today's queue: due reviews first, then untouched new words
    // (capped by the daily allowance of new words, default 20/day).
    QVector<WordEntry> buildQueue();

    WordEntry entryFor(const QString& word);

    // grade: 0 = 不认识 (due today again), 1 = 模糊 (due tomorrow),
    //        2 = 认识 (stage + 1 -> 1/2/4/7/15/30 days)
    bool grade(const QString& word, int grade);

    int introducedToday() const; // new words introduced today in the active book
    int dueReviewCount() const;  // due reviews in the active book
    int studiedCount() const;
    int historyWrong(const QString& word) const;
    int wrongWordCount() const; // wrong words in the active book

    int dailyNewLimit() const;
    bool setDailyNewLimit(int n);

    // Shortcut that reveals the meaning on the study card (empty = Space).
    QString revealShortcut() const;
    bool setRevealShortcut(const QString& seq);

    // Customizable shortcuts, stored as settings key "hk_<action>".
    QString hotkey(const QString& action, const QString& fallback) const;
    bool setHotkey(const QString& action, const QString& seq);

    // Dictation / listening: words to play. onlyLearned = words already in
    // progress (due first); otherwise random words from the active book.
    QVector<WordEntry> practiceWords(int count, bool onlyLearned);

    // Last-used controls on the dictation/listening page (mode, source,
    // count, repeats, gap, show-text toggles), so it reopens as you left it.
    QString listenPref(const QString& key, const QString& fallback = {}) const;
    bool setListenPref(const QString& key, const QString& value);

    // Vocabulary-size estimate: the active book ordered by exam frequency.
    QStringList rankedWords();
    int bookTotal() const;
    bool markMastered(const QString& word); // stage maxed -> never queued

    // Feedback beep, English voice and speaking rate (SAPI rate -10..10).
    bool beepEnabled() const;
    bool setBeepEnabled(bool on);
    QString voiceName() const; // "" = system default English voice
    bool setVoiceName(const QString& name);
    int voiceRate() const;
    bool setVoiceRate(int rate);

    // Daily reminder (works while the app is running): "HH:mm", empty = off.
    QString reminderTime() const;
    bool setReminderTime(const QString& hhmm);
    bool checkedInToday() const;

    // Daily check-in: one row per finished study day.
    bool recordCheckin();
    QStringList checkinDays() const; // yyyy-MM-dd, newest first
    int streak() const;              // consecutive days ending today/yesterday

    // Example sentence (bundled corpus) and word forms for a card.
    ExampleSentence exampleFor(const QString& word) const;
    static QString describeExchange(const QString& exchange);

    // Wrong words in the active book, for the "export mistakes" command.
    QStringList wrongWords() const;

    // Progress backup: settings + books + progress + check-ins as one JSON.
    QJsonObject exportProgress() const;
    bool importProgress(const QJsonObject& data, QString* error);

    // Word books: built-in CET-4 list (empty name) or imported txt books.
    QStringList customBooks() const;
    QString activeBook() const; // "" = built-in CET-4 list
    bool setActiveBook(const QString& name);
    int customWordCount() const; // words in the active book

    // Imports a named list (one word per line); an existing book of the
    // same name is replaced.
    bool importCustomBook(const QString& name, const QStringList& words,
                          int* foundOut, int* skippedOut);
    bool mergeCustomBook(const QString& name, const QStringList& words,
                         int* foundOut, int* skippedOut);
    bool removeCustomBook(const QString& name);
    bool renameCustomBook(const QString& from, const QString& to);
    QStringList customBookWords(const QString& name) const; // in import order

    // Words / learned count for the combo labels ("" = built-in CET-4).
    QPair<int, int> bookStat(const QString& name) const;

    // Quiz: a word to ask (prefers already-learned words) and wrong options.
    WordEntry quizTarget();
    WordEntry quizWrongTarget(); // only words answered wrong before
    QVector<WordEntry> quizDistractors(const QString& excludeWord, int count);
    bool recordQuiz(const QString& word, bool correct);

private:
    bool ensureSchema();
    int activeBookId() const;
    WordEntry fetchEntry(const QSqlDatabase& db, const QString& word);
    static QString todayExpr(int plusDays);
    QString setting(const QString& key, const QString& fallback = {}) const;
    bool setSetting(const QString& key, const QString& value);

    QSqlDatabase m_dict;
    QSqlDatabase m_prog;
    bool m_open = false;

    QHash<QString, ExampleSentence> m_examples;
    bool m_examplesLoaded = false;
    void loadExamples();
};
