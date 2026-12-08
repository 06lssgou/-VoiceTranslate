#include "Dictionary.h"

#include <QHash>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

Dictionary::~Dictionary() {
    if (m_open) {
        QSqlDatabase::database(m_connection).close();
    }
    if (QSqlDatabase::contains(m_connection))
        QSqlDatabase::removeDatabase(m_connection);
}

bool Dictionary::open(const QString& dbPath) {
    if (m_open)
        return true;
    if (QSqlDatabase::contains(m_connection))
        QSqlDatabase::removeDatabase(m_connection);

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connection);
    db.setDatabaseName(dbPath);
    db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
    if (!db.open())
        return false;

    QSqlQuery q(db);
    if (!q.exec(QStringLiteral(
            "SELECT name FROM sqlite_master WHERE type='table' AND name='stardict'"))) {
        db.close();
        return false;
    }
    m_open = true;
    return true;
}

bool Dictionary::isEnglishLookupCandidate(const QString& text) {
    const QString t = text.trimmed();
    if (t.isEmpty() || t.length() > 40)
        return false;
    static const QRegularExpression re(
        QStringLiteral("^[A-Za-z][A-Za-z'\\- ]{0,39}$"));
    if (!re.match(t).hasMatch())
        return false;
    return t.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts)
               .size() <= 3;
}

bool Dictionary::isChineseLookupCandidate(const QString& text) {
    const QString t = text.trimmed();
    if (t.isEmpty() || t.length() > 12)
        return false;
    static const QRegularExpression re(QStringLiteral("^[\\x{4E00}-\\x{9FFF}]+$"));
    return re.match(t).hasMatch();
}

QString Dictionary::queryTranslation(const QString& word) {
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT word, phonetic, translation, exchange FROM stardict "
        "WHERE word = ? COLLATE NOCASE LIMIT 1"));
    q.addBindValue(word);
    if (!q.exec() || !q.next())
        return {};
    return formatEntry(q.value(0).toString(), q.value(1).toString(),
                       q.value(2).toString(), q.value(3).toString());
}

std::optional<QString> Dictionary::lookup(const QString& english) {
    if (!m_open)
        return std::nullopt;
    const QString w = english.trimmed();
    if (w.isEmpty())
        return std::nullopt;

    // Try the word as written, lowercase, and capitalized (proper nouns).
    QStringList candidates;
    candidates << w << w.toLower();
    if (!candidates.contains(w[0].toUpper() + w.mid(1)))
        candidates << (w[0].toUpper() + w.mid(1));

    // Simple morphological fallbacks: plural / past / participle / adverb.
    const QString lower = w.toLower();
    auto add = [&candidates](const QString& stem) {
        if (!stem.isEmpty() && !candidates.contains(stem))
            candidates << stem;
    };
    if (lower.endsWith(QStringLiteral("ies")))
        add(lower.left(lower.size() - 3) + QStringLiteral("y"));
    if (lower.endsWith(QStringLiteral("es")))
        add(lower.left(lower.size() - 2));
    if (lower.endsWith(QStringLiteral("s")))
        add(lower.left(lower.size() - 1));
    if (lower.endsWith(QStringLiteral("ied")))
        add(lower.left(lower.size() - 3) + QStringLiteral("y"));
    if (lower.endsWith(QStringLiteral("ed"))) {
        add(lower.left(lower.size() - 2));
        add(lower.left(lower.size() - 1));
    }
    if (lower.endsWith(QStringLiteral("ing"))) {
        add(lower.left(lower.size() - 3));
        add(lower.left(lower.size() - 3) + QStringLiteral("e"));
    }
    if (lower.endsWith(QStringLiteral("ly")))
        add(lower.left(lower.size() - 2));

    for (const QString& c : candidates) {
        const QString r = queryTranslation(c);
        if (!r.isEmpty()) {
            if (c.compare(w, Qt::CaseInsensitive) != 0)
                return QStringLiteral("（词形还原为 “%1”）\n%2").arg(c, r);
            return r;
        }
    }
    return std::nullopt;
}

std::optional<QString> Dictionary::reverseLookup(const QString& chinese) {
    if (!m_open)
        return std::nullopt;
    QSqlDatabase db = QSqlDatabase::database(m_connection);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT word, phonetic, translation FROM stardict "
        "WHERE translation LIKE '%' || ? || '%' "
        "ORDER BY CAST(NULLIF(collins, '') AS INTEGER) DESC, "
        "         CAST(NULLIF(frq, '') AS INTEGER) ASC "
        "LIMIT 10"));
    q.addBindValue(chinese);
    if (!q.exec())
        return std::nullopt;

    QStringList lines;
    while (q.next()) {
        const QString word = q.value(0).toString();
        const QString phonetic = q.value(1).toString();
        QString trans = q.value(2).toString();
        trans.replace(QStringLiteral("\r"), QStringLiteral(""));
        const QStringList parts =
            trans.split(QChar('\n'), Qt::SkipEmptyParts);
        QString first = parts.isEmpty() ? QString() : parts.first().trimmed();
        if (first.length() > 50)
            first = first.left(50) + QStringLiteral("…");
        QString line = word;
        if (!phonetic.isEmpty())
            line += QStringLiteral("  [") + phonetic + QStringLiteral("]");
        if (!first.isEmpty())
            line += QStringLiteral("  ") + first;
        lines << line;
    }
    if (lines.isEmpty())
        return std::nullopt;
    return lines.join(QChar('\n'));
}

QString Dictionary::formatEntry(const QString& word, const QString& phonetic,
                                const QString& translation, const QString& exchange) {
    QString out = word;
    if (!phonetic.trimmed().isEmpty())
        out += QStringLiteral("  [") + phonetic.trimmed() + QStringLiteral("]");

    QString trans = translation;
    trans.replace(QStringLiteral("\r"), QString());
    QStringList lines;
    for (QString line : trans.split(QChar('\n'))) {
        line = line.trimmed();
        if (!line.isEmpty())
            lines << line;
    }
    if (lines.isEmpty())
        out += QStringLiteral("\n（词库中暂无中文释义）");
    else
        out += QChar('\n') + lines.join(QChar('\n'));

    // Decode the exchange field, e.g. p:went/d:gone/i:going/3:goes
    if (!exchange.trimmed().isEmpty()) {
        const QHash<QString, QString> labels = {
            {QStringLiteral("p"), QStringLiteral("过去式")},
            {QStringLiteral("d"), QStringLiteral("过去分词")},
            {QStringLiteral("i"), QStringLiteral("现在分词")},
            {QStringLiteral("3"), QStringLiteral("第三人称单数")},
            {QStringLiteral("r"), QStringLiteral("比较级")},
            {QStringLiteral("t"), QStringLiteral("最高级")},
            {QStringLiteral("s"), QStringLiteral("复数")},
        };
        QStringList forms;
        for (QString item : exchange.split(QChar('/'), Qt::SkipEmptyParts)) {
            const int colon = item.indexOf(QChar(':'));
            if (colon <= 0)
                continue;
            const QString key = item.left(colon);
            const QString val = item.mid(colon + 1);
            if (labels.contains(key) && !val.isEmpty())
                forms << labels.value(key) + QStringLiteral(": ") + val;
        }
        if (!forms.isEmpty())
            out += QStringLiteral("\n————\n") + forms.join(QStringLiteral("   "));
    }
    return out;
}
