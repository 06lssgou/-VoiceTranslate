#pragma once

#include <QString>
#include <optional>

// Offline ECDICT dictionary (English <-> Chinese), backed by SQLite.
class Dictionary {
public:
    ~Dictionary();

    bool open(const QString& dbPath);
    bool isOpen() const { return m_open; }

    // Exact / morphological lookup for an English word or short phrase.
    std::optional<QString> lookup(const QString& english);

    // Chinese -> English candidates.
    std::optional<QString> reverseLookup(const QString& chinese);

    static bool isEnglishLookupCandidate(const QString& text);
    static bool isChineseLookupCandidate(const QString& text);

private:
    QString queryTranslation(const QString& word);
    QString formatEntry(const QString& word, const QString& phonetic,
                        const QString& translation, const QString& exchange);

    bool m_open = false;
    QString m_connection = QStringLiteral("ecdict");
};
