#include "Translator.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QUrlQuery>
#include <QRegularExpression>

namespace {
// MyMemory rejects queries longer than ~500 bytes, so split conservatively.
constexpr int kMaxChunkChars = 400;
}

Translator::Translator(QObject* parent) : QObject(parent) {}

void Translator::translate(const QString& text, const QString& from, const QString& to) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        emit failed(QStringLiteral("没有可翻译的内容"));
        return;
    }
    m_from = from;
    m_to = to;
    m_parts = splitText(trimmed, kMaxChunkChars);
    m_results.clear();
    m_idx = 0;
    requestNext();
}

QStringList Translator::splitText(const QString& text, int maxChars) {
    QStringList out;
    static const QRegularExpression sep(QStringLiteral("(?<=[。！？!?.;；\\n])"));
    const QStringList sentences = text.split(sep, Qt::SkipEmptyParts);

    QString current;
    auto flush = [&]() {
        if (!current.trimmed().isEmpty())
            out << current.trimmed();
        current.clear();
    };

    for (const QString& s : sentences) {
        if (s.length() > maxChars) {
            flush();
            // hard-split very long sentence
            for (int i = 0; i < s.length(); i += maxChars)
                out << s.mid(i, maxChars).trimmed();
            continue;
        }
        if (current.length() + s.length() > maxChars)
            flush();
        current += s;
    }
    flush();
    if (out.isEmpty())
        out << text.left(maxChars);
    return out;
}

void Translator::requestNext() {
    if (m_idx < 0)
        return;
    if (m_idx >= m_parts.size()) {
        const int done = m_idx;
        m_idx = -1;
        emit finished(m_results.join(m_results.size() > 1 ? QStringLiteral("\n") : QString()));
        Q_UNUSED(done);
        return;
    }

    QUrl url(QStringLiteral("https://api.mymemory.translated.net/get"));
    QUrlQuery q;
    q.addQueryItem(QStringLiteral("q"), m_parts.at(m_idx));
    q.addQueryItem(QStringLiteral("langpair"),
                   m_from + QStringLiteral("|") + m_to);
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("VoiceTranslate/1.0"));
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                     QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply* reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (m_idx < 0)
            return;

        if (reply->error() != QNetworkReply::NoError) {
            const int bad = m_idx;
            m_idx = -1;
            emit failed(QStringLiteral("网络请求失败: ") + reply->errorString()
                        + QStringLiteral("(%1)").arg(bad));
            return;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        const QJsonObject obj = doc.object();
        const QString status = obj.value(QStringLiteral("responseStatus")).toVariant().toString();
        const QJsonObject data = obj.value(QStringLiteral("responseData")).toObject();
        QString translated = data.value(QStringLiteral("translatedText")).toString();

        if (status != QStringLiteral("200") || translated.isEmpty()
            || translated.contains(QStringLiteral("MYMEMORY WARNING"), Qt::CaseInsensitive)) {
            m_idx = -1;
            emit failed(QStringLiteral("翻译服务返回异常（可能今日免费额度已用完，或输入过长）"));
            return;
        }

        // MyMemory sometimes returns HTML entities
        translated.replace(QStringLiteral("&#39;"), QStringLiteral("'"));
        translated.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
        translated.replace(QStringLiteral("&amp;"), QStringLiteral("&"));

        m_results << translated;
        ++m_idx;
        requestNext();
    });
}
