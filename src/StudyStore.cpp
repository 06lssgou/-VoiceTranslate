#include "StudyStore.h"

#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace {
const char* kWordbookFilter = "(tag LIKE '%cet4%')";
const char* kFreqOrder =
    "ORDER BY (tag LIKE '%gk%') ASC, "
    "CASE WHEN frq IS NULL OR frq = 0 THEN 999999 ELSE frq END, "
    "CASE WHEN collins IS NULL OR collins = '' THEN 0 ELSE CAST(collins AS INTEGER) END DESC";

int intervalForStage(int stage) {
    static const int iv[] = {1, 2, 4, 7, 15, 30};
    return iv[qBound(0, stage, 5)];
}
} // namespace

StudyStore::~StudyStore() {
    if (m_dict.isOpen())
        m_dict.close();
    if (m_prog.isOpen())
        m_prog.close();
    m_dict = QSqlDatabase();
    m_prog = QSqlDatabase();
    QSqlDatabase::removeDatabase(QStringLiteral("study_dict"));
    QSqlDatabase::removeDatabase(QStringLiteral("study_progress"));
}

int StudyStore::dailyNewLimit() const {
    if (!m_open)
        return 20;
    QSqlQuery q(m_prog);
    if (q.exec(QStringLiteral(
            "SELECT value FROM settings WHERE key = 'daily_new'")) &&
        q.next())
        return qBound(1, q.value(0).toInt(), 200);
    return 20;
}

bool StudyStore::setDailyNewLimit(int n) {
    if (!m_open)
        return false;
    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral(
        "INSERT INTO settings(key, value) VALUES('daily_new', ?) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value"));
    q.addBindValue(qBound(1, n, 200));
    return q.exec();
}

QString StudyStore::revealShortcut() const {
    if (!m_open)
        return QStringLiteral("Space");
    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral("SELECT value FROM settings WHERE key = 'reveal_shortcut'"));
    if (q.exec() && q.next()) {
        const QString v = q.value(0).toString().trimmed();
        if (!v.isEmpty())
            return v;
    }
    return QStringLiteral("Space");
}

bool StudyStore::setRevealShortcut(const QString& seq) {
    return setSetting(QStringLiteral("reveal_shortcut"), seq.trimmed());
}

QString StudyStore::hotkey(const QString& action, const QString& fallback) const {
    QString v = setting(QStringLiteral("hk_%1").arg(action)).trimmed();
    // Older builds kept the study-page key in "reveal_shortcut".
    if (v.isEmpty() && action == QLatin1String("reveal"))
        v = setting(QStringLiteral("reveal_shortcut")).trimmed();
    return v.isEmpty() ? fallback : v;
}

bool StudyStore::setHotkey(const QString& action, const QString& seq) {
    return setSetting(QStringLiteral("hk_%1").arg(action), seq.trimmed());
}

QVector<WordEntry> StudyStore::practiceWords(int count, bool onlyLearned) {
    QVector<WordEntry> out;
    if (!m_open || count <= 0)
        return out;
    const int bookId = activeBookId();

    if (onlyLearned) {
        QSqlQuery q(m_prog);
        if (bookId >= 0)
            q.prepare(QStringLiteral(
                "SELECT p.word FROM progress p JOIN custom_words c "
                "ON c.word = p.word AND c.book_id = ? "
                "ORDER BY p.due ASC, p.last DESC LIMIT ?"));
        else
            q.prepare(QStringLiteral(
                "SELECT p.word FROM progress p JOIN dict.stardict s ON s.word = p.word "
                "WHERE %1 ORDER BY p.due ASC, p.last DESC LIMIT ?")
                          .arg(QString::fromLatin1(kWordbookFilter).replace(
                              QStringLiteral("tag"), QStringLiteral("s.tag"))));
        q.addBindValue(bookId);
        q.addBindValue(count);
        if (q.exec())
            while (q.next())
                out.append(fetchEntry(m_dict, q.value(0).toString()));
        if (!out.isEmpty())
            return out; // 没学过的词时退回随机
    }

    QSqlQuery q(m_dict);
    if (bookId >= 0) {
        q.prepare(QStringLiteral(
            "SELECT s.word FROM stardict s JOIN prog.custom_words c ON c.word = s.word "
            "WHERE c.book_id = ? ORDER BY RANDOM() LIMIT ?"));
        q.addBindValue(bookId);
    } else {
        q.prepare(QStringLiteral(
            "SELECT word FROM stardict WHERE %1 AND translation <> '' "
            "AND word GLOB '*[A-Za-z]*' ORDER BY RANDOM() LIMIT ?")
                  .arg(QString::fromLatin1(kWordbookFilter)));
    }
    q.addBindValue(count);
    if (q.exec())
        while (q.next())
            out.append(fetchEntry(m_dict, q.value(0).toString()));
    return out;
}

QStringList StudyStore::rankedWords() {
    QStringList out;
    if (!m_open)
        return out;
    const int bookId = activeBookId();
    QSqlQuery q(m_dict);
    if (bookId >= 0) {
        q.prepare(QStringLiteral(
            "SELECT s.word FROM stardict s JOIN prog.custom_words c ON c.word = s.word "
            "WHERE c.book_id = ? ORDER BY c.ord"));
        q.addBindValue(bookId);
    } else {
        q.prepare(QStringLiteral(
            "SELECT word FROM stardict WHERE %1 AND translation <> '' "
            "AND word GLOB '*[A-Za-z]*' %2")
                  .arg(QString::fromLatin1(kWordbookFilter),
                       QString::fromLatin1(kFreqOrder)));
    }
    if (q.exec())
        while (q.next())
            out << q.value(0).toString();
    return out;
}

int StudyStore::bookTotal() const {
    if (!m_open)
        return 0;
    const int bookId = activeBookId();
    QSqlQuery q(m_dict);
    if (bookId >= 0) {
        q.prepare(QStringLiteral(
            "SELECT COUNT(*) FROM stardict s JOIN prog.custom_words c ON c.word = s.word "
            "WHERE c.book_id = ?"));
        q.addBindValue(bookId);
    } else {
        q.prepare(QStringLiteral("SELECT COUNT(*) FROM stardict WHERE %1 "
                                 "AND translation <> '' AND word GLOB '*[A-Za-z]*'")
                      .arg(QString::fromLatin1(kWordbookFilter)));
    }
    if (q.exec() && q.next())
        return q.value(0).toInt();
    return 0;
}

bool StudyStore::markMastered(const QString& word) {
    if (!m_open)
        return false;
    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral(
        "INSERT INTO progress(word, stage, due, first_seen, seen, last) "
        "VALUES(?, 6, date('now','localtime','+3650 day'), date('now','localtime'), 0, "
        "datetime('now','localtime')) "
        "ON CONFLICT(word) DO UPDATE SET stage = 6, "
        "due = date('now','localtime','+3650 day')"));
    q.addBindValue(word);
    if (!q.exec()) {
        qWarning() << "[study] markMastered:" << q.lastError().text();
        return false;
    }
    return true;
}

QString StudyStore::listenPref(const QString& key, const QString& fallback) const {
    return setting(QStringLiteral("listen_%1").arg(key), fallback);
}

bool StudyStore::setListenPref(const QString& key, const QString& value) {
    return setSetting(QStringLiteral("listen_%1").arg(key), value);
}

QString StudyStore::setting(const QString& key, const QString& fallback) const {
    if (!m_open)
        return fallback;
    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral("SELECT value FROM settings WHERE key = ?"));
    q.addBindValue(key);
    if (q.exec() && q.next())
        return q.value(0).toString();
    return fallback;
}

bool StudyStore::setSetting(const QString& key, const QString& value) {
    if (!m_open)
        return false;
    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral(
        "INSERT INTO settings(key, value) VALUES(?, ?) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value"));
    q.addBindValue(key);
    q.addBindValue(value);
    return q.exec();
}

bool StudyStore::beepEnabled() const {
    return setting(QStringLiteral("beep"), QStringLiteral("1")) != QStringLiteral("0");
}

bool StudyStore::setBeepEnabled(bool on) {
    return setSetting(QStringLiteral("beep"), on ? QStringLiteral("1") : QStringLiteral("0"));
}

QString StudyStore::voiceName() const {
    return setting(QStringLiteral("voice_name"));
}

bool StudyStore::setVoiceName(const QString& name) {
    return setSetting(QStringLiteral("voice_name"), name);
}

int StudyStore::voiceRate() const {
    return qBound(-5, setting(QStringLiteral("voice_rate"), QStringLiteral("0")).toInt(), 5);
}

bool StudyStore::setVoiceRate(int rate) {
    return setSetting(QStringLiteral("voice_rate"), QString::number(qBound(-5, rate, 5)));
}

QString StudyStore::reminderTime() const {
    return setting(QStringLiteral("reminder_time"));
}

bool StudyStore::setReminderTime(const QString& hhmm) {
    return setSetting(QStringLiteral("reminder_time"), hhmm.trimmed());
}

bool StudyStore::checkedInToday() const {
    return checkinDays().contains(QDate::currentDate().toString(Qt::ISODate));
}

bool StudyStore::recordCheckin() {
    if (!m_open)
        return false;
    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO checkins(day) VALUES(date('now','localtime'))"));
    return q.exec();
}

QStringList StudyStore::checkinDays() const {
    QStringList days;
    if (!m_open)
        return days;
    QSqlQuery q(m_prog);
    if (q.exec(QStringLiteral("SELECT day FROM checkins ORDER BY day DESC")))
        while (q.next())
            days.append(q.value(0).toString());
    return days;
}

int StudyStore::streak() const {
    if (!m_open)
        return 0;
    QSet<QString> days;
    for (const QString& d : checkinDays())
        days.insert(d);

    QDate day = QDate::currentDate();
    // a day counts until midnight; before today is studied, yesterday's run shows
    if (!days.contains(day.toString(Qt::ISODate)))
        day = day.addDays(-1);
    int run = 0;
    while (days.contains(day.toString(Qt::ISODate))) {
        ++run;
        day = day.addDays(-1);
    }
    return run;
}

void StudyStore::loadExamples() {
    if (m_examplesLoaded)
        return;
    m_examplesLoaded = true;
    const QString base = QCoreApplication::applicationDirPath();
    QStringList candidates{
        base + QStringLiteral("/data/examples.tsv"),
        base + QStringLiteral("/../data/examples.tsv"),
        QDir::currentPath() + QStringLiteral("/data/examples.tsv"),
    };
    for (const QString& path : candidates) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        while (!f.atEnd()) {
            const QString line = QString::fromUtf8(f.readLine()).trimmed();
            const QStringList parts = line.split(QLatin1Char('\t'));
            if (parts.size() < 3)
                continue;
            m_examples.insert(parts.at(0).toLower(),
                              ExampleSentence{parts.at(1), parts.at(2)});
        }
        qInfo() << "[study] examples loaded" << m_examples.size() << "from" << path;
        return;
    }
    qWarning() << "[study] examples.tsv not found";
}

ExampleSentence StudyStore::exampleFor(const QString& word) const {
    const_cast<StudyStore*>(this)->loadExamples();
    return m_examples.value(word.trimmed().toLower());
}

// "p:went/d:gone/i:going" -> "过去式 went · 过去分词 gone · 现在分词 going"
QString StudyStore::describeExchange(const QString& exchange) {
    if (exchange.trimmed().isEmpty())
        return {};
    static const QHash<QString, QString> names{
        {QStringLiteral("p"), QStringLiteral("过去式")},
        {QStringLiteral("d"), QStringLiteral("过去分词")},
        {QStringLiteral("i"), QStringLiteral("现在分词")},
        {QStringLiteral("3"), QStringLiteral("第三人称单数")},
        {QStringLiteral("s"), QStringLiteral("复数")},
        {QStringLiteral("r"), QStringLiteral("比较级")},
        {QStringLiteral("t"), QStringLiteral("最高级")},
    };
    QStringList out;
    for (const QString& part : exchange.split(QLatin1Char('/'), Qt::SkipEmptyParts)) {
        const int colon = part.indexOf(QLatin1Char(':'));
        if (colon <= 0)
            continue;
        const QString tag = part.left(colon);
        const QString forms = part.mid(colon + 1).trimmed();
        const QString label = names.value(tag);
        if (label.isEmpty() || forms.isEmpty())
            continue;
        out << QStringLiteral("%1 %2").arg(label, forms);
    }
    return out.join(QStringLiteral(" · "));
}

QStringList StudyStore::wrongWords() const {
    QStringList words;
    if (!m_open)
        return words;
    QSqlQuery q(m_prog);
    const int bookId = activeBookId();
    if (bookId >= 0) {
        q.prepare(QStringLiteral(
            "SELECT p.word FROM progress p JOIN custom_words c "
            "ON c.word = p.word AND c.book_id = ? "
            "WHERE p.wrong > 0 ORDER BY p.wrong DESC, p.word ASC"));
        q.addBindValue(bookId);
    } else {
        q.prepare(QStringLiteral(
            "SELECT p.word FROM progress p JOIN dict.stardict s ON s.word = p.word "
            "WHERE p.wrong > 0 AND %1 ORDER BY p.wrong DESC, p.word ASC")
                      .arg(QString::fromLatin1(kWordbookFilter).replace(
                          QStringLiteral("tag"), QStringLiteral("s.tag"))));
    }
    if (q.exec())
        while (q.next())
            words.append(q.value(0).toString());
    return words;
}

QJsonObject StudyStore::exportProgress() const {
    QJsonObject root;
    if (!m_open)
        return root;
    root.insert(QStringLiteral("app"), QStringLiteral("VoiceTranslate"));
    root.insert(QStringLiteral("format"), 1);
    root.insert(QStringLiteral("exported"),
                QDateTime::currentDateTime().toString(Qt::ISODate));

    QJsonObject settingsObj;
    QSqlQuery s(m_prog);
    if (s.exec(QStringLiteral("SELECT key, value FROM settings")))
        while (s.next())
            settingsObj.insert(s.value(0).toString(), s.value(1).toString());
    root.insert(QStringLiteral("settings"), settingsObj);

    QJsonArray books;
    QSqlQuery b(m_prog);
    if (b.exec(QStringLiteral(
            "SELECT id, name FROM custom_books ORDER BY id"))) {
        while (b.next()) {
            QJsonObject book;
            book.insert(QStringLiteral("name"), b.value(1).toString());
            QJsonArray words;
            QSqlQuery w(m_prog);
            w.prepare(QStringLiteral(
                "SELECT word FROM custom_words WHERE book_id = ? ORDER BY ord"));
            w.addBindValue(b.value(0).toInt());
            if (w.exec())
                while (w.next())
                    words.append(w.value(0).toString());
            book.insert(QStringLiteral("words"), words);
            books.append(book);
        }
    }
    root.insert(QStringLiteral("books"), books);

    QJsonArray progress;
    QSqlQuery p(m_prog);
    if (p.exec(QStringLiteral(
            "SELECT word, stage, due, seen, wrong, correct FROM progress"))) {
        while (p.next()) {
            QJsonObject row;
            row.insert(QStringLiteral("word"), p.value(0).toString());
            row.insert(QStringLiteral("stage"), p.value(1).toInt());
            row.insert(QStringLiteral("due"), p.value(2).toString());
            row.insert(QStringLiteral("seen"), p.value(3).toInt());
            row.insert(QStringLiteral("wrong"), p.value(4).toInt());
            row.insert(QStringLiteral("correct"), p.value(5).toInt());
            progress.append(row);
        }
    }
    root.insert(QStringLiteral("progress"), progress);

    QJsonArray days;
    for (const QString& d : checkinDays())
        days.append(d);
    root.insert(QStringLiteral("checkins"), days);
    return root;
}

bool StudyStore::importProgress(const QJsonObject& data, QString* error) {
    if (!m_open) {
        *error = QStringLiteral("词库未打开");
        return false;
    }
    if (data.value(QStringLiteral("app")).toString() != QStringLiteral("VoiceTranslate")) {
        *error = QStringLiteral("不是本软件的备份文件");
        return false;
    }

    m_prog.transaction();
    auto fail = [this, error](const QString& msg) {
        m_prog.rollback();
        *error = msg;
        return false;
    };

    const QJsonObject settingsObj = data.value(QStringLiteral("settings")).toObject();
    for (auto it = settingsObj.begin(); it != settingsObj.end(); ++it)
        if (!setSetting(it.key(), it.value().toString()))
            return fail(QStringLiteral("写入设置失败"));

    for (const QJsonValue& bv : data.value(QStringLiteral("books")).toArray()) {
        const QJsonObject book = bv.toObject();
        const QString name = book.value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty() || name == QStringLiteral("四级词汇"))
            continue;
        QSqlQuery find(m_prog);
        find.prepare(QStringLiteral("SELECT id FROM custom_books WHERE name = ?"));
        find.addBindValue(name);
        int bookId = -1;
        if (find.exec() && find.next())
            bookId = find.value(0).toInt();
        if (bookId < 0) {
            QSqlQuery ins(m_prog);
            ins.prepare(QStringLiteral(
                "INSERT INTO custom_books(name, created) VALUES(?, date('now','localtime'))"));
            ins.addBindValue(name);
            if (!ins.exec())
                return fail(QStringLiteral("创建词书「%1」失败").arg(name));
            bookId = ins.lastInsertId().toInt();
        }
        int ord = 0;
        for (const QJsonValue& wv : book.value(QStringLiteral("words")).toArray()) {
            QSqlQuery ins(m_prog);
            ins.prepare(QStringLiteral(
                "INSERT OR IGNORE INTO custom_words(book_id, word, ord) VALUES(?, ?, ?)"));
            ins.addBindValue(bookId);
            ins.addBindValue(wv.toString());
            ins.addBindValue(ord++);
            if (!ins.exec())
                return fail(QStringLiteral("导入词书「%1」的单词失败").arg(name));
        }
    }

    int rows = 0;
    for (const QJsonValue& pv : data.value(QStringLiteral("progress")).toArray()) {
        const QJsonObject row = pv.toObject();
        const QString word = row.value(QStringLiteral("word")).toString();
        if (word.isEmpty())
            continue;
        QSqlQuery ins(m_prog);
        ins.prepare(QStringLiteral(
            "INSERT INTO progress(word, stage, due, first_seen, seen, wrong, correct) "
            "VALUES(?, ?, ?, date('now','localtime'), ?, ?, ?) "
            "ON CONFLICT(word) DO UPDATE SET stage = excluded.stage, due = excluded.due, "
            "seen = excluded.seen, wrong = excluded.wrong, correct = excluded.correct"));
        ins.addBindValue(word);
        ins.addBindValue(row.value(QStringLiteral("stage")).toInt());
        ins.addBindValue(row.value(QStringLiteral("due")).toString());
        ins.addBindValue(row.value(QStringLiteral("seen")).toInt());
        ins.addBindValue(row.value(QStringLiteral("wrong")).toInt());
        ins.addBindValue(row.value(QStringLiteral("correct")).toInt());
        if (!ins.exec())
            return fail(QStringLiteral("导入进度失败（%1）").arg(word));
        ++rows;
    }

    for (const QJsonValue& dv : data.value(QStringLiteral("checkins")).toArray()) {
        QSqlQuery ins(m_prog);
        ins.prepare(QStringLiteral("INSERT OR IGNORE INTO checkins(day) VALUES(?)"));
        ins.addBindValue(dv.toString());
        if (!ins.exec())
            return fail(QStringLiteral("导入打卡记录失败"));
    }

    if (!m_prog.commit()) {
        m_prog.rollback();
        *error = QStringLiteral("保存失败");
        return false;
    }
    qInfo() << "[study] imported backup, progress rows" << rows;
    return true;
}

QStringList StudyStore::customBooks() const {
    QStringList names;
    if (!m_open)
        return names;
    QSqlQuery q(m_prog);
    if (q.exec(QStringLiteral("SELECT name FROM custom_books ORDER BY id")))
        while (q.next())
            names.append(q.value(0).toString());
    return names;
}

QString StudyStore::activeBook() const {
    if (!m_open)
        return {};
    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral("SELECT value FROM settings WHERE key = 'active_book'"));
    if (!q.exec() || !q.next())
        return {};
    const QString name = q.value(0).toString();
    if (name.isEmpty())
        return {};
    QSqlQuery chk(m_prog);
    chk.prepare(QStringLiteral("SELECT 1 FROM custom_books WHERE name = ?"));
    chk.addBindValue(name);
    return (chk.exec() && chk.next()) ? name : QString();
}

bool StudyStore::setActiveBook(const QString& name) {
    if (!m_open)
        return false;
    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral(
        "INSERT INTO settings(key, value) VALUES('active_book', ?) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value"));
    q.addBindValue(name);
    return q.exec();
}

int StudyStore::activeBookId() const {
    const QString name = activeBook();
    if (name.isEmpty())
        return -1;
    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral("SELECT id FROM custom_books WHERE name = ?"));
    q.addBindValue(name);
    return (q.exec() && q.next()) ? q.value(0).toInt() : -1;
}

int StudyStore::customWordCount() const {
    const int bookId = activeBookId();
    if (bookId < 0)
        return 0;
    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral("SELECT COUNT(*) FROM custom_words WHERE book_id = ?"));
    q.addBindValue(bookId);
    if (q.exec() && q.next())
        return q.value(0).toInt();
    return 0;
}

bool StudyStore::importCustomBook(const QString& rawName, const QStringList& words,
                                  int* foundOut, int* skippedOut) {
    if (!m_open)
        return false;
    const QString name = rawName.trimmed();
    if (name.isEmpty())
        return false;

    m_prog.transaction();

    QSqlQuery find(m_prog);
    find.prepare(QStringLiteral("SELECT id FROM custom_books WHERE name = ?"));
    find.addBindValue(name);
    int bookId = -1;
    if (find.exec() && find.next()) {
        bookId = find.value(0).toInt();
        QSqlQuery del(m_prog);
        del.prepare(QStringLiteral("DELETE FROM custom_words WHERE book_id = ?"));
        del.addBindValue(bookId);
        if (!del.exec()) {
            m_prog.rollback();
            return false;
        }
    } else {
        QSqlQuery insBook(m_prog);
        insBook.prepare(QStringLiteral(
            "INSERT INTO custom_books(name, created) VALUES(?, date('now','localtime'))"));
        insBook.addBindValue(name);
        if (!insBook.exec()) {
            m_prog.rollback();
            return false;
        }
        bookId = insBook.lastInsertId().toInt();
    }

    int found = 0, skipped = 0;
    QStringList seen;

    QSqlQuery probe(m_prog);
    probe.prepare(QStringLiteral(
        "SELECT word FROM dict.stardict WHERE word = ? COLLATE NOCASE "
        "AND translation <> '' LIMIT 1"));

    QSqlQuery ins(m_prog);
    ins.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO custom_words(book_id, word, ord) VALUES(?, ?, ?)"));

    int ord = 0;
    for (const QString& raw : words) {
        const QString w = raw.trimmed();
        if (w.isEmpty())
            continue;
        const QString key = w.toLower();
        if (seen.contains(key)) {
            ++skipped;
            continue;
        }
        seen.append(key);

        probe.addBindValue(w);
        if (!probe.exec() || !probe.next()) {
            ++skipped;
            continue;
        }
        const QString canonical = probe.value(0).toString();
        ins.addBindValue(bookId);
        ins.addBindValue(canonical);
        ins.addBindValue(ord++);
        ins.exec();
        ++found;
    }

    if (!m_prog.commit()) {
        m_prog.rollback();
        return false;
    }
    if (foundOut)
        *foundOut = found;
    if (skippedOut)
        *skippedOut = skipped;
    qInfo() << "[study] imported book" << name << "found" << found << "skipped"
            << skipped;
    return true;
}

bool StudyStore::removeCustomBook(const QString& name) {
    if (!m_open)
        return false;
    const int bookId = [&]() {
        QSqlQuery q(m_prog);
        q.prepare(QStringLiteral("SELECT id FROM custom_books WHERE name = ?"));
        q.addBindValue(name);
        return (q.exec() && q.next()) ? q.value(0).toInt() : -1;
    }();
    if (bookId < 0)
        return false;

    m_prog.transaction();
    QSqlQuery delWords(m_prog);
    delWords.prepare(QStringLiteral("DELETE FROM custom_words WHERE book_id = ?"));
    delWords.addBindValue(bookId);
    QSqlQuery delBook(m_prog);
    delBook.prepare(QStringLiteral("DELETE FROM custom_books WHERE id = ?"));
    delBook.addBindValue(bookId);
    if (!delWords.exec() || !delBook.exec() || !m_prog.commit()) {
        m_prog.rollback();
        return false;
    }
    if (activeBook() == name)
        setActiveBook(QString());
    qInfo() << "[study] book removed" << name;
    return true;
}

bool StudyStore::mergeCustomBook(const QString& name, const QStringList& words,
                                 int* foundOut, int* skippedOut) {
    if (!m_open)
        return false;
    QSqlQuery find(m_prog);
    find.prepare(QStringLiteral("SELECT id FROM custom_books WHERE name = ?"));
    find.addBindValue(name);
    if (!find.exec() || !find.next())
        return false;
    const int bookId = find.value(0).toInt();

    QSet<QString> existing;
    QSqlQuery ex(m_prog);
    ex.prepare(QStringLiteral("SELECT word FROM custom_words WHERE book_id = ?"));
    ex.addBindValue(bookId);
    if (ex.exec())
        while (ex.next())
            existing.insert(ex.value(0).toString().toLower());

    QSqlQuery maxOrd(m_prog);
    maxOrd.prepare(QStringLiteral(
        "SELECT COALESCE(MAX(ord), -1) FROM custom_words WHERE book_id = ?"));
    maxOrd.addBindValue(bookId);
    int ord = (maxOrd.exec() && maxOrd.next()) ? maxOrd.value(0).toInt() + 1 : 0;

    QSqlQuery probe(m_prog);
    probe.prepare(QStringLiteral(
        "SELECT word FROM dict.stardict WHERE word = ? COLLATE NOCASE "
        "AND translation <> '' LIMIT 1"));
    QSqlQuery ins(m_prog);
    ins.prepare(QStringLiteral(
        "INSERT OR IGNORE INTO custom_words(book_id, word, ord) VALUES(?, ?, ?)"));

    int found = 0, skipped = 0;
    m_prog.transaction();
    for (const QString& raw : words) {
        const QString w = raw.trimmed();
        if (w.isEmpty())
            continue;
        const QString key = w.toLower();
        if (existing.contains(key)) {
            ++skipped;
            continue;
        }
        existing.insert(key);
        probe.addBindValue(w);
        if (!probe.exec() || !probe.next()) {
            ++skipped;
            continue;
        }
        ins.addBindValue(bookId);
        ins.addBindValue(probe.value(0).toString());
        ins.addBindValue(ord++);
        ins.exec();
        ++found;
    }
    if (!m_prog.commit()) {
        m_prog.rollback();
        return false;
    }
    if (foundOut)
        *foundOut = found;
    if (skippedOut)
        *skippedOut = skipped;
    qInfo() << "[study] merged into" << name << "found" << found << "skipped" << skipped;
    return true;
}

bool StudyStore::renameCustomBook(const QString& from, const QString& rawTo) {
    if (!m_open || from.isEmpty())
        return false;
    const QString to = rawTo.trimmed();
    if (to.isEmpty())
        return false;
    QSqlQuery chk(m_prog);
    chk.prepare(QStringLiteral("SELECT 1 FROM custom_books WHERE name = ?"));
    chk.addBindValue(to);
    if (chk.exec() && chk.next())
        return false; // name already used

    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral("UPDATE custom_books SET name = ? WHERE name = ?"));
    q.addBindValue(to);
    q.addBindValue(from);
    if (!q.exec())
        return false;

    QSqlQuery act(m_prog);
    act.prepare(QStringLiteral("SELECT value FROM settings WHERE key = 'active_book'"));
    if (act.exec() && act.next() && act.value(0).toString() == from)
        setActiveBook(to);
    qInfo() << "[study] book renamed" << from << "->" << to;
    return true;
}

QStringList StudyStore::customBookWords(const QString& name) const {
    QStringList out;
    if (!m_open)
        return out;
    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral(
        "SELECT word FROM custom_words WHERE book_id = "
        "(SELECT id FROM custom_books WHERE name = ?) ORDER BY ord"));
    q.addBindValue(name);
    if (q.exec())
        while (q.next())
            out.append(q.value(0).toString());
    return out;
}

QPair<int, int> StudyStore::bookStat(const QString& name) const {
    int total = 0, learned = 0;
    if (!m_open)
        return {0, 0};
    const int bookId = name.isEmpty() ? -1 : [&]() {
        QSqlQuery q(m_prog);
        q.prepare(QStringLiteral("SELECT id FROM custom_books WHERE name = ?"));
        q.addBindValue(name);
        return (q.exec() && q.next()) ? q.value(0).toInt() : -1;
    }();
    if (!name.isEmpty() && bookId < 0)
        return {0, 0};

    if (bookId >= 0) {
        QSqlQuery t(m_prog), l(m_prog);
        t.prepare(QStringLiteral("SELECT COUNT(*) FROM custom_words WHERE book_id = ?"));
        t.addBindValue(bookId);
        l.prepare(QStringLiteral(
            "SELECT COUNT(*) FROM custom_words c JOIN progress p ON p.word = c.word "
            "WHERE c.book_id = ?"));
        l.addBindValue(bookId);
        if (t.exec() && t.next())
            total = t.value(0).toInt();
        if (l.exec() && l.next())
            learned = l.value(0).toInt();
    } else {
        QSqlQuery t(m_dict);
        if (t.exec(QStringLiteral(
                "SELECT COUNT(*) FROM stardict WHERE %1 AND translation <> ''")
                       .arg(QString::fromLatin1(kWordbookFilter))) &&
            t.next())
            total = t.value(0).toInt();
        QSqlQuery l(m_prog);
        if (l.exec(QStringLiteral(
                "SELECT COUNT(*) FROM progress p JOIN dict.stardict s ON s.word = p.word "
                "WHERE %1")
                       .arg(QString::fromLatin1(kWordbookFilter).replace(
                           QStringLiteral("tag"), QStringLiteral("s.tag")))) &&
            l.next())
            learned = l.value(0).toInt();
    }
    return {learned, total};
}

WordEntry StudyStore::quizWrongTarget() {
    if (!m_open)
        return {};
    QSqlQuery q(m_prog);
    const int bookId = activeBookId();
    if (bookId >= 0) {
        q.prepare(QStringLiteral(
            "SELECT p.word FROM progress p JOIN custom_words c "
            "ON c.word = p.word AND c.book_id = ? WHERE p.wrong > 0 "
            "ORDER BY (ABS(RANDOM()) * 1.0) / (p.wrong * 3 + 1) ASC LIMIT 1"));
        q.addBindValue(bookId);
    } else {
        q.prepare(QStringLiteral(
            "SELECT p.word FROM progress p JOIN dict.stardict s ON s.word = p.word "
            "WHERE p.wrong > 0 AND %1 "
            "ORDER BY (ABS(RANDOM()) * 1.0) / (p.wrong * 3 + 1) ASC LIMIT 1")
                      .arg(QString::fromLatin1(kWordbookFilter).replace(
                          QStringLiteral("tag"), QStringLiteral("s.tag"))));
    }
    if (q.exec() && q.next()) {
        WordEntry e = fetchEntry(m_dict, q.value(0).toString());
        if (e.word.contains(QRegularExpression(QStringLiteral("[A-Za-z]"))))
            return e;
    }
    return {};
}

QString StudyStore::todayExpr(int plusDays) {
    if (plusDays <= 0)
        return QStringLiteral("date('now','localtime')");
    return QStringLiteral("date('now','localtime','+%1 day')").arg(plusDays);
}

bool StudyStore::open(const QString& dictPath, const QString& progressPath) {
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE")))
        return false;

    m_dict = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                       QStringLiteral("study_dict"));
    m_dict.setDatabaseName(QDir::toNativeSeparators(dictPath));
    m_dict.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
    if (!m_dict.open()) {
        qWarning() << "[study] cannot open dict:" << m_dict.lastError().text();
        return false;
    }

    QDir().mkpath(QFileInfo(progressPath).absolutePath());
    m_prog = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                       QStringLiteral("study_progress"));
    m_prog.setDatabaseName(QDir::toNativeSeparators(progressPath));
    if (!m_prog.open()) {
        qWarning() << "[study] cannot open progress:" << m_prog.lastError().text();
        return false;
    }

    m_open = ensureSchema();
    if (m_open) {
        // make progress visible to the dictionary connection ("prog.progress")
        QSqlQuery attach(m_dict);
        attach.prepare(QStringLiteral("ATTACH DATABASE ? AS prog"));
        attach.addBindValue(QDir::toNativeSeparators(progressPath));
        if (!attach.exec()) {
            qWarning() << "[study] attach:" << attach.lastError().text();
            m_open = false;
        }
    }
    if (m_open) {
        // and the dictionary visible to the progress connection ("dict.stardict")
        QSqlQuery attach(m_prog);
        attach.prepare(QStringLiteral("ATTACH DATABASE ? AS dict"));
        attach.addBindValue(QDir::toNativeSeparators(dictPath));
        if (!attach.exec()) {
            qWarning() << "[study] attach dict:" << attach.lastError().text();
            m_open = false;
        }
    }
    qInfo() << "[study] opened, dict" << dictPath << "progress" << progressPath
            << "ok =" << m_open;
    return m_open;
}

bool StudyStore::ensureSchema() {
    QSqlQuery q(m_prog);
    if (!q.exec(QStringLiteral(R"(
            CREATE TABLE IF NOT EXISTS progress(
                word TEXT PRIMARY KEY,
                stage INTEGER NOT NULL DEFAULT 0,
                due TEXT NOT NULL,
                first_seen TEXT NOT NULL,
                seen INTEGER NOT NULL DEFAULT 0,
                correct INTEGER NOT NULL DEFAULT 0,
                wrong INTEGER NOT NULL DEFAULT 0,
                last TEXT NOT NULL DEFAULT ''
            ))"))) {
        qWarning() << "[study] schema:" << q.lastError().text();
        return false;
    }
    if (!q.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS settings(key TEXT PRIMARY KEY, value TEXT)"))) {
        qWarning() << "[study] settings schema:" << q.lastError().text();
        return false;
    }
    if (!q.exec(QStringLiteral(R"(
            CREATE TABLE IF NOT EXISTS custom_books(
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                name TEXT NOT NULL UNIQUE,
                created TEXT NOT NULL DEFAULT ''
            ))"))) {
        qWarning() << "[study] books schema:" << q.lastError().text();
        return false;
    }

    if (!q.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS checkins(day TEXT PRIMARY KEY)"))) {
        qWarning() << "[study] checkins schema:" << q.lastError().text();
        return false;
    }

    // migrate the old single custom_words(word PK, ord) table into a book
    QSqlQuery info(m_prog);
    bool legacy = false;
    bool hasBookId = false;
    if (info.exec(QStringLiteral("PRAGMA table_info(custom_words)"))) {
        bool tableExists = false;
        while (info.next()) {
            tableExists = true;
            if (info.value(1).toString() == QStringLiteral("book_id"))
                hasBookId = true;
        }
        legacy = tableExists && !hasBookId;
    }
    if (legacy) {
        m_prog.transaction();
        const QStringList steps = {
            QStringLiteral("ALTER TABLE custom_words RENAME TO custom_words_legacy"),
            QStringLiteral(
                "CREATE TABLE custom_words(book_id INTEGER NOT NULL, "
                "word TEXT NOT NULL, ord INTEGER, PRIMARY KEY(book_id, word))"),
            QStringLiteral(
                "INSERT INTO custom_books(name, created) "
                "SELECT '我的词单', date('now','localtime') "
                "WHERE EXISTS(SELECT 1 FROM custom_words_legacy)"),
            QStringLiteral(
                "INSERT INTO custom_words(book_id, word, ord) "
                "SELECT (SELECT id FROM custom_books WHERE name='我的词单'), "
                "word, ord FROM custom_words_legacy"),
            QStringLiteral("DROP TABLE custom_words_legacy"),
        };
        bool ok = true;
        for (const QString& sql : steps) {
            if (!q.exec(sql)) {
                qWarning() << "[study] migrate:" << q.lastError().text();
                ok = false;
                break;
            }
        }
        if (!ok || !m_prog.commit()) {
            m_prog.rollback();
            return false;
        }
        QSqlQuery cnt(m_prog);
        if (cnt.exec(QStringLiteral("SELECT COUNT(*) FROM custom_words")) &&
            cnt.next() && cnt.value(0).toInt() > 0)
            setActiveBook(QStringLiteral("我的词单"));
        qInfo() << "[study] migrated legacy custom list to book 我的词单";
    } else if (!hasBookId) {
        if (!q.exec(QStringLiteral(
                "CREATE TABLE IF NOT EXISTS custom_words(book_id INTEGER NOT NULL, "
                "word TEXT NOT NULL, ord INTEGER, PRIMARY KEY(book_id, word))"))) {
            qWarning() << "[study] custom schema:" << q.lastError().text();
            return false;
        }
    }
    return true;
}

WordEntry StudyStore::entryFor(const QString& word) {
    if (!m_open)
        return {};
    return fetchEntry(m_dict, word.trimmed());
}

WordEntry StudyStore::fetchEntry(const QSqlDatabase& db, const QString& word) {    WordEntry e;
    e.word = word;
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT phonetic, translation, exchange FROM stardict "
        "WHERE word = ? COLLATE NOCASE"));
    q.addBindValue(word);
    if (q.exec() && q.next()) {
        e.phonetic = q.value(0).toString();
        e.translation = q.value(1).toString();
        e.exchange = q.value(2).toString();
    }
    return e;
}

QVector<WordEntry> StudyStore::buildQueue() {
    QVector<WordEntry> queue;
    if (!m_open)
        return queue;

    const int newAllowance = qMax(0, dailyNewLimit() - introducedToday());

    // 1) due reviews, restricted to the active book
    {
        QSqlQuery q(m_prog);
        const int bookId = activeBookId();
        if (bookId >= 0) {
            q.prepare(QStringLiteral(
                "SELECT p.word FROM progress p JOIN custom_words c "
                "ON c.word = p.word AND c.book_id = ? "
                "WHERE p.due <= date('now','localtime') "
                "ORDER BY p.due ASC, p.seen DESC LIMIT 200"));
            q.addBindValue(bookId);
        } else {
            q.prepare(QStringLiteral(
                "SELECT p.word FROM progress p JOIN dict.stardict s ON s.word = p.word "
                "WHERE p.due <= date('now','localtime') AND %1 "
                "ORDER BY p.due ASC, p.seen DESC LIMIT 200")
                          .arg(QString::fromLatin1(kWordbookFilter).replace(
                              QStringLiteral("tag"), QStringLiteral("s.tag"))));
        }
        if (q.exec()) {
            while (q.next()) {
                WordEntry e = fetchEntry(m_dict, q.value(0).toString());
                e.isNew = false;
                queue.append(e);
            }
        }
    }

    // 2) new words: the imported list (in its own order) or the built-in
    //    CET-4 list (harder words first, then by frequency)
    if (newAllowance > 0) {
        QSqlQuery q(m_dict);
        const int bookId = activeBookId();
        if (bookId >= 0) {
            q.prepare(QStringLiteral(
                "SELECT s.word, s.phonetic, s.translation FROM stardict s "
                "JOIN prog.custom_words c ON c.word = s.word AND c.book_id = ? "
                "WHERE s.word NOT IN (SELECT word FROM prog.progress) "
                "ORDER BY c.ord LIMIT ?"));
            q.addBindValue(bookId);
        } else {
            q.prepare(QStringLiteral(
                          "SELECT word, phonetic, translation FROM stardict "
                          "WHERE %1 AND translation <> '' "
                          "AND word GLOB '*[A-Za-z]*' "
                          "AND word NOT IN (SELECT word FROM prog.progress) "
                          "%2 LIMIT ?")
                          .arg(QString::fromLatin1(kWordbookFilter),
                               QString::fromLatin1(kFreqOrder)));
        }
        q.addBindValue(newAllowance);
        if (q.exec()) {
            while (q.next()) {
                WordEntry e;
                e.word = q.value(0).toString();
                e.phonetic = q.value(1).toString();
                e.translation = q.value(2).toString();
                e.isNew = true;
                queue.append(e);
            }
        } else {
            qWarning() << "[study] new words query:" << q.lastError().text();
        }
    }

    qInfo() << "[study] queue built, total" << queue.size() << "newAllowance"
            << newAllowance;
    return queue;
}

bool StudyStore::grade(const QString& word, int grade) {
    if (!m_open)
        return false;

    QSqlQuery sel(m_prog);
    sel.prepare(QStringLiteral(
        "SELECT stage, seen, correct, wrong FROM progress WHERE word = ?"));
    sel.addBindValue(word);
    int stage = 0, seen = 0, correct = 0, wrong = 0;
    bool exists = sel.exec() && sel.next();
    if (exists) {
        stage = sel.value(0).toInt();
        seen = sel.value(1).toInt();
        correct = sel.value(2).toInt();
        wrong = sel.value(3).toInt();
    }

    int newStage = stage;
    int plusDays = 0;
    if (grade == 2) {
        plusDays = intervalForStage(stage);
        newStage = qMin(stage + 1, 5);
        ++correct;
    } else if (grade == 1) {
        // fuzzy lowers the stage so the next interval stays short
        newStage = qMax(0, stage - 1);
        plusDays = 1;
        ++correct;
    } else {
        plusDays = 0;
        newStage = 0;
        ++wrong;
    }
    ++seen;

    const QString dueExpr = todayExpr(plusDays);
    QSqlQuery up(m_prog);
    if (exists) {
        up.prepare(QStringLiteral(
                       "UPDATE progress SET stage=?, due=%1, seen=?, correct=?, "
                       "wrong=?, last=date('now','localtime') WHERE word=?")
                       .arg(dueExpr));
        up.addBindValue(newStage);
        up.addBindValue(seen);
        up.addBindValue(correct);
        up.addBindValue(wrong);
        up.addBindValue(word);
    } else {
        up.prepare(QStringLiteral(
                       "INSERT INTO progress(word, stage, due, first_seen, seen, "
                       "correct, wrong, last) VALUES(?,?,%1,"
                       "date('now','localtime'),?,?,?,date('now','localtime'))")
                       .arg(dueExpr));
        up.addBindValue(word);
        up.addBindValue(newStage);
        up.addBindValue(seen);
        up.addBindValue(correct);
        up.addBindValue(wrong);
    }
    if (!up.exec()) {
        qWarning() << "[study] grade:" << up.lastError().text();
        return false;
    }
    qInfo() << "[study] grade" << word << "g" << grade << "stage" << stage << "->"
            << newStage << "due in" << plusDays << "day(s)";
    return true;
}

int StudyStore::introducedToday() const {
    if (!m_open)
        return 0;
    QSqlQuery q(m_prog);
    const int bookId = activeBookId();
    if (bookId >= 0) {
        q.prepare(QStringLiteral(
            "SELECT COUNT(*) FROM progress p JOIN custom_words c "
            "ON c.word = p.word AND c.book_id = ? "
            "WHERE p.first_seen = date('now','localtime')"));
        q.addBindValue(bookId);
    } else {
        q.prepare(QStringLiteral(
            "SELECT COUNT(*) FROM progress p JOIN dict.stardict s ON s.word = p.word "
            "WHERE p.first_seen = date('now','localtime') AND %1")
                      .arg(QString::fromLatin1(kWordbookFilter).replace(
                          QStringLiteral("tag"), QStringLiteral("s.tag"))));
    }
    if (q.exec() && q.next())
        return q.value(0).toInt();
    return 0;
}

int StudyStore::dueReviewCount() const {
    if (!m_open)
        return 0;
    QSqlQuery q(m_prog);
    const int bookId = activeBookId();
    if (bookId >= 0) {
        q.prepare(QStringLiteral(
            "SELECT COUNT(*) FROM progress p JOIN custom_words c "
            "ON c.word = p.word AND c.book_id = ? "
            "WHERE p.due <= date('now','localtime')"));
        q.addBindValue(bookId);
    } else {
        q.prepare(QStringLiteral(
            "SELECT COUNT(*) FROM progress p JOIN dict.stardict s ON s.word = p.word "
            "WHERE p.due <= date('now','localtime') AND %1")
                      .arg(QString::fromLatin1(kWordbookFilter).replace(
                          QStringLiteral("tag"), QStringLiteral("s.tag"))));
    }
    if (q.exec() && q.next())
        return q.value(0).toInt();
    return 0;
}

int StudyStore::historyWrong(const QString& word) const {
    if (!m_open)
        return 0;
    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral("SELECT wrong FROM progress WHERE word = ?"));
    q.addBindValue(word);
    if (q.exec() && q.next())
        return q.value(0).toInt();
    return 0;
}

int StudyStore::wrongWordCount() const {
    if (!m_open)
        return 0;
    QSqlQuery q(m_prog);
    const int bookId = activeBookId();
    if (bookId >= 0) {
        q.prepare(QStringLiteral(
            "SELECT COUNT(*) FROM progress p JOIN custom_words c "
            "ON c.word = p.word AND c.book_id = ? WHERE p.wrong > 0"));
        q.addBindValue(bookId);
    } else {
        q.prepare(QStringLiteral(
            "SELECT COUNT(*) FROM progress p JOIN dict.stardict s ON s.word = p.word "
            "WHERE p.wrong > 0 AND %1")
                      .arg(QString::fromLatin1(kWordbookFilter).replace(
                          QStringLiteral("tag"), QStringLiteral("s.tag"))));
    }
    if (q.exec() && q.next())
        return q.value(0).toInt();
    return 0;
}

int StudyStore::studiedCount() const {
    if (!m_open)
        return 0;
    QSqlQuery q(m_prog);
    if (q.exec(QStringLiteral("SELECT COUNT(*) FROM progress")) && q.next())
        return q.value(0).toInt();
    return 0;
}

WordEntry StudyStore::quizTarget() {
    if (!m_open)
        return {};

    // Prefer words already met in study (80%), otherwise any CET-4 word.
    const int bookId = activeBookId();
    const int learned = studiedCount();
    if (learned > 0 && (QRandomGenerator::global()->bounded(100) < 80)) {
        QSqlQuery q(m_prog);
        if (bookId >= 0) {
            // words answered wrong more often are picked more often
            q.prepare(QStringLiteral(
                "SELECT p.word FROM progress p JOIN custom_words c ON c.word = p.word "
                "AND c.book_id = ? "
                "ORDER BY (ABS(RANDOM()) * 1.0) / (p.wrong * 3 + 1) ASC LIMIT 1"));
            q.addBindValue(bookId);
        } else {
            q.prepare(QStringLiteral(
                "SELECT p.word FROM progress p JOIN dict.stardict s ON s.word = p.word "
                "WHERE %1 "
                "ORDER BY (ABS(RANDOM()) * 1.0) / (p.wrong * 3 + 1) ASC LIMIT 1")
                          .arg(QString::fromLatin1(kWordbookFilter).replace(
                              QStringLiteral("tag"), QStringLiteral("s.tag"))));
        }
        if (q.exec() && q.next()) {
            WordEntry e = fetchEntry(m_dict, q.value(0).toString());
            if (e.word.contains(QRegularExpression(QStringLiteral("[A-Za-z]"))))
                return e;
        }
    }

    QSqlQuery q(m_dict);
    if (bookId >= 0) {
        q.prepare(QStringLiteral(
            "SELECT s.word, s.phonetic, s.translation FROM stardict s "
            "JOIN prog.custom_words c ON c.word = s.word AND c.book_id = ? "
            "ORDER BY RANDOM() LIMIT 1"));
        q.addBindValue(bookId);
        if (q.exec() && q.next()) {
            WordEntry e;
            e.word = q.value(0).toString();
            e.phonetic = q.value(1).toString();
            e.translation = q.value(2).toString();
            return e;
        }
    }
    if (q.exec(QStringLiteral(
                   "SELECT word, phonetic, translation FROM stardict WHERE %1 "
                   "AND translation <> '' AND word GLOB '*[A-Za-z]*' "
                   "AND word NOT LIKE '% %' ORDER BY RANDOM() LIMIT 1")
                   .arg(QString::fromLatin1(kWordbookFilter))) &&
        q.next()) {
        WordEntry e;
        e.word = q.value(0).toString();
        e.phonetic = q.value(1).toString();
        e.translation = q.value(2).toString();
        return e;
    }
    return {};
}

QVector<WordEntry> StudyStore::quizDistractors(const QString& excludeWord, int count) {
    QVector<WordEntry> out;
    if (!m_open)
        return out;
    QSqlQuery q(m_dict);
    q.prepare(QStringLiteral(
                  "SELECT word, phonetic, translation FROM stardict WHERE %1 "
                  "AND translation <> '' AND word GLOB '*[A-Za-z]*' "
                  "AND word NOT LIKE ? AND word <> ? "
                  "ORDER BY RANDOM() LIMIT ?")
                  .arg(QString::fromLatin1(kWordbookFilter)));
    q.addBindValue(QStringLiteral("% %"));
    q.addBindValue(excludeWord);
    q.addBindValue(count * 3);
    if (!q.exec())
        return out;
    while (q.next() && out.size() < count) {
        WordEntry e;
        e.word = q.value(0).toString();
        e.phonetic = q.value(1).toString();
        e.translation = q.value(2).toString();
        out.append(e);
    }
    return out;
}

bool StudyStore::recordQuiz(const QString& word, bool correct) {
    if (!m_open)
        return false;
    QSqlQuery q(m_prog);
    q.prepare(QStringLiteral(
        "UPDATE progress SET %1 = %1 + 1, last = date('now','localtime') "
        "WHERE word = ?")
                  .arg(correct ? QStringLiteral("correct") : QStringLiteral("wrong")));
    q.addBindValue(word);
    return q.exec();
}
