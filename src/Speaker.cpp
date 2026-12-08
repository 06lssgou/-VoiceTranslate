#include "Speaker.h"

#include <QDebug>
#include <QRegularExpression>

#include <sapi.h>
#include <sphelper.h>
#include <windows.h>

namespace {
ISpVoice* g_voice = nullptr;
bool g_tried = false;
QString g_wantVoice;
int g_rate = 0;
ULONG g_lastStream = 0;

void applyVoice();

// The stream id handed back by Speak() is the reliable end-of-speech marker:
// SPVOICESTATUS has no "last queued stream" field in this SDK.
bool voiceSpeaking() {
    if (!g_voice || !g_lastStream)
        return false;
    SPVOICESTATUS status{};
    if (FAILED(g_voice->GetStatus(&status, nullptr)))
        return false;
    if (!(status.dwRunningState & 1u)) // bit 0 = producing a stream
        return false;
    return status.ulCurrentStream < g_lastStream;
}

bool initVoice() {
    if (g_tried)
        return g_voice != nullptr;
    g_tried = true;

    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
        qWarning() << "[speaker] CoInitialize failed" << hr;
        return false;
    }
    if (FAILED(CoCreateInstance(CLSID_SpVoice, nullptr, CLSCTX_ALL, IID_ISpVoice,
                                reinterpret_cast<void**>(&g_voice))) ||
        !g_voice) {
        qWarning() << "[speaker] no SAPI voice";
        g_voice = nullptr;
        return false;
    }
    g_voice->SetRate(g_rate);
    applyVoice();
    return true;
}

// Match the wanted display name against the installed token descriptions and
// hand the token to the voice; an empty/unknown name keeps the system default.
void applyVoice() {
    if (!g_voice || g_wantVoice.isEmpty())
        return;
    ISpObjectTokenCategory* category = nullptr;
    IEnumSpObjectTokens* tokens = nullptr;
    if (FAILED(CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_ALL,
                                IID_ISpObjectTokenCategory,
                                reinterpret_cast<void**>(&category))) ||
        !category)
        return;

    const HRESULT catHr =
        category->SetId(SPCAT_VOICES, FALSE);
    if (SUCCEEDED(catHr) &&
        SUCCEEDED(category->EnumTokens(nullptr, nullptr, &tokens)) && tokens) {
        ULONG count = 0;
        if (SUCCEEDED(tokens->GetCount(&count))) {
            for (ULONG i = 0; i < count; ++i) {
                ISpObjectToken* token = nullptr;
                if (FAILED(tokens->Item(i, &token)) || !token)
                    continue;
                LPWSTR desc = nullptr;
                if (SUCCEEDED(SpGetDescription(token, &desc)) && desc) {
                    const QString name = QString::fromWCharArray(desc);
                    CoTaskMemFree(desc);
                    if (name == g_wantVoice) {
                        g_voice->SetVoice(token);
                        qInfo() << "[speaker] voice ->" << name;
                        token->Release();
                        break;
                    }
                }
                token->Release();
            }
        }
        tokens->Release();
    }
    category->Release();
}
} // namespace

QStringList Speaker::englishVoices() {
    QStringList names;
    if (!initVoice())
        return names;

    ISpObjectTokenCategory* category = nullptr;
    if (FAILED(CoCreateInstance(CLSID_SpObjectTokenCategory, nullptr, CLSCTX_ALL,
                                IID_ISpObjectTokenCategory,
                                reinterpret_cast<void**>(&category))) ||
        !category)
        return names;

    IEnumSpObjectTokens* tokens = nullptr;
    if (SUCCEEDED(category->SetId(SPCAT_VOICES, FALSE)) &&
        SUCCEEDED(category->EnumTokens(nullptr, nullptr, &tokens)) && tokens) {
        ULONG count = 0;
        if (SUCCEEDED(tokens->GetCount(&count))) {
            for (ULONG i = 0; i < count; ++i) {
                ISpObjectToken* token = nullptr;
                if (FAILED(tokens->Item(i, &token)) || !token)
                    continue;
                LPWSTR desc = nullptr;
                bool english = false;
                if (SUCCEEDED(SpGetDescription(token, &desc)) && desc) {
                    const QString name = QString::fromWCharArray(desc);
                    // language attribute, e.g. "Language=409" for English (US)
                    LPWSTR lang = nullptr;
                    english = SUCCEEDED(token->GetStringValue(L"Language", &lang))
                              && lang && (QString::fromWCharArray(lang) == QStringLiteral("409")
                                          || QString::fromWCharArray(lang)
                                                 .startsWith(QStringLiteral("809")));
                    if (lang)
                        CoTaskMemFree(lang);
                    if (english || name.contains(QStringLiteral("English"), Qt::CaseInsensitive))
                        names << name;
                    CoTaskMemFree(desc);
                }
                token->Release();
            }
        }
        tokens->Release();
    }
    category->Release();
    names.removeDuplicates();
    return names;
}

void Speaker::setVoice(const QString& name) {
    g_wantVoice = name;
    if (initVoice())
        applyVoice();
}

void Speaker::setRate(int rate) {
    g_rate = qBound(-10, rate, 10);
    if (g_voice)
        g_voice->SetRate(g_rate);
}

bool Speaker::isSpeaking() { return voiceSpeaking(); }

void Speaker::stop() {
    if (!g_voice)
        return;
    // Purging the queue without new text cancels whatever is queued.
    g_voice->Speak(nullptr, SPF_PURGEBEFORESPEAK, nullptr);
    g_lastStream = 0;
}

bool Speaker::speak(const QString& text) {
    QString word = text.trimmed();
    word.remove(QRegularExpression(QStringLiteral("[^A-Za-z' -]")));
    if (word.isEmpty())
        return false;
    if (!initVoice())
        return false;

    // the lang attribute makes SAPI pick an English voice even when the
    // system default voice is Chinese
    const QString xml = QStringLiteral("<lang langid=\"409\">%1</lang>").arg(
        word.toHtmlEscaped());
    ULONG stream = 0;
    const HRESULT hr = g_voice->Speak(
        reinterpret_cast<LPCWSTR>(xml.utf16()), SPF_ASYNC | SPF_IS_XML, &stream);
    if (FAILED(hr)) {
        qWarning() << "[speaker] Speak failed" << hr;
        return false;
    }
    if (stream)
        g_lastStream = stream;
    qInfo() << "[speaker] speak" << word;
    return true;
}
