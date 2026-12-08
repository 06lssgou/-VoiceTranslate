#pragma once

#include <QObject>
#include <QNetworkAccessManager>
#include <QStringList>

// Free translation via MyMemory API (https://mymemory.translated.net/doc/spec.php)
class Translator : public QObject {
    Q_OBJECT
public:
    explicit Translator(QObject* parent = nullptr);

    // from / to: "zh-CN" or "en"
    void translate(const QString& text, const QString& from, const QString& to);
    bool busy() const { return m_idx >= 0; }

signals:
    void finished(const QString& translated);
    void failed(const QString& error);

private:
    void requestNext();
    static QStringList splitText(const QString& text, int maxBytes);

    QNetworkAccessManager m_nam;
    QStringList m_parts;
    QStringList m_results;
    QString m_from;
    QString m_to;
    int m_idx = -1;
};
