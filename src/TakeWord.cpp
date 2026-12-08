#include "TakeWord.h"

#include "Speaker.h"

#include <QApplication>
#include <QClipboard>
#include <QCursor>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QKeySequence>
#include <QMimeData>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include <windows.h>

namespace {

// Qt key -> Windows virtual key for the keys the hotkey editor yields.
WORD toVirtualKey(int key) {
    if (key >= Qt::Key_A && key <= Qt::Key_Z)
        return WORD('A' + (key - Qt::Key_A));
    if (key >= Qt::Key_0 && key <= Qt::Key_9)
        return WORD('0' + (key - Qt::Key_0));
    if (key >= Qt::Key_F1 && key <= Qt::Key_F24)
        return WORD(VK_F1 + (key - Qt::Key_F1));
    switch (key) {
    case Qt::Key_Space: return VK_SPACE;
    case Qt::Key_Return:
    case Qt::Key_Enter: return VK_RETURN;
    case Qt::Key_Tab: return VK_TAB;
    case Qt::Key_Escape: return VK_ESCAPE;
    case Qt::Key_Insert: return VK_INSERT;
    case Qt::Key_Delete: return VK_DELETE;
    case Qt::Key_Home: return VK_HOME;
    case Qt::Key_End: return VK_END;
    case Qt::Key_PageUp: return VK_PRIOR;
    case Qt::Key_PageDown: return VK_NEXT;
    case Qt::Key_Left: return VK_LEFT;
    case Qt::Key_Right: return VK_RIGHT;
    case Qt::Key_Up: return VK_UP;
    case Qt::Key_Down: return VK_DOWN;
    case Qt::Key_Plus: return VK_OEM_PLUS;
    case Qt::Key_Comma: return VK_OEM_COMMA;
    case Qt::Key_Period: return VK_OEM_PERIOD;
    case Qt::Key_Minus: return VK_OEM_MINUS;
    case Qt::Key_Slash: return VK_OEM_2;
    default: return 0;
    }
}

UINT toModifiers(Qt::KeyboardModifiers mods) {
    UINT out = 0;
    if (mods & Qt::CTRL)
        out |= MOD_CONTROL;
    if (mods & Qt::ALT)
        out |= MOD_ALT;
    if (mods & Qt::SHIFT)
        out |= MOD_SHIFT;
    if (mods & Qt::META)
        out |= MOD_WIN;
    return out | MOD_NOREPEAT;
}

// Copy the selection of whatever window is in front the way a user would
// (Ctrl+C), read the clipboard back, then put the old clipboard content in.
QString grabSelection(QString* error) {
    QClipboard* cb = QGuiApplication::clipboard();
    const QString saved = cb->text();
    const quint64 before = GetClipboardSequenceNumber();

    INPUT inputs[4] = {};
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = VK_CONTROL;
    inputs[1].type = INPUT_KEYBOARD;
    inputs[1].ki.wVk = 'C';
    inputs[2].type = INPUT_KEYBOARD;
    inputs[2].ki.wVk = 'C';
    inputs[2].ki.dwFlags = KEYEVENTF_KEYUP;
    inputs[3].type = INPUT_KEYBOARD;
    inputs[3].ki.wVk = VK_CONTROL;
    inputs[3].ki.dwFlags = KEYEVENTF_KEYUP;
    if (SendInput(4, inputs, sizeof(INPUT)) != 4) {
        if (error)
            *error = QStringLiteral("模拟按键被系统拦截，请手动 Ctrl+C 后用「剪贴板取词」");
        return {};
    }

    for (int i = 0; i < 30; ++i) {
        Sleep(20);
        if (GetClipboardSequenceNumber() != before)
            break;
    }
    const quint64 after = GetClipboardSequenceNumber();
    const QString text = cb->text();
    if (after == before && text == saved) {
        if (error)
            *error = QStringLiteral("没有取到内容：先在别的软件里选中英文单词，再按热键");
        return {};
    }
    if (!saved.isEmpty()) {
        auto* mime = new QMimeData;
        mime->setText(saved);
        cb->setMimeData(mime);
    }
    return text;
}

QString normalizeTaken(const QString& raw) {
    const QString firstLine = raw.section(QLatin1Char('\n'), 0, 0).trimmed();
    static const QRegularExpression kNonWord(QStringLiteral("[^A-Za-z'’-]"));
    const QString word = firstLine.section(kNonWord, 0, 0);
    return word.left(40);
}

} // namespace

TakeWord::TakeWord(Dictionary* dict, QObject* parent) : QObject(parent), m_dict(dict) {
    // A hidden top-level window owns the registration, so WM_HOTKEY still
    // arrives while our main window is in the background.
    m_sink = new QWidget(nullptr);
    m_sink->setWindowFlags(Qt::Tool | Qt::WindowDoesNotAcceptFocus);
    m_sink->createWinId();
    m_sink->hide();

    QCoreApplication::instance()->installNativeEventFilter(this);
    m_filterInstalled = true;
}

TakeWord::~TakeWord() {
    unregister();
    if (m_filterInstalled)
        QCoreApplication::instance()->removeNativeEventFilter(this);
}

void TakeWord::setHotkey(const QString& portableSeq) {
    unregister();
    m_hotkey = portableSeq.trimmed();
    if (m_hotkey.isEmpty()) {
        m_error = QStringLiteral("取词热键已关闭");
        emit stateChanged();
        return;
    }
    if (!m_filterInstalled)
        m_error = QStringLiteral("当前环境不支持全局热键");
    else
        registerHotkey(m_hotkey);
    emit stateChanged();
}

bool TakeWord::registerHotkey(const QString& portableSeq) {
    const QKeySequence seq(portableSeq, QKeySequence::PortableText);
    if (seq.isEmpty()) {
        m_error = QStringLiteral("取词热键无法识别");
        return false;
    }
    const QKeyCombination comb = seq[0];
    // A bare key registered globally would swallow that key in every app.
    if (!(comb.keyboardModifiers() & (Qt::CTRL | Qt::ALT | Qt::META))) {
        m_error = QStringLiteral("全局取词必须带 Ctrl / Alt / Win 修饰键");
        return false;
    }
    const WORD vk = toVirtualKey(comb.key());
    if (!vk) {
        m_error = QStringLiteral("这个键不支持作为全局热键，换字母/数字/F 键");
        return false;
    }
    if (!RegisterHotKey(reinterpret_cast<HWND>(m_sink->winId()), m_hotId,
                        toModifiers(comb.keyboardModifiers()), vk)) {
        m_error = QStringLiteral("全局热键注册失败（可能已被其他程序占用）");
        return false;
    }
    m_registered = true;
    m_error.clear();
    return true;
}

void TakeWord::unregister() {
    if (!m_registered)
        return;
    UnregisterHotKey(reinterpret_cast<HWND>(m_sink->winId()), m_hotId);
    m_registered = false;
}

bool TakeWord::nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) {
    if (eventType != "windows" || !message)
        return false;
    auto* msg = static_cast<MSG*>(message);
    if (msg->message != WM_HOTKEY || int(msg->wParam) != m_hotId)
        return false;
    QTimer::singleShot(0, this, [this]() { takeNow(); });
    *result = 0;
    return true;
}

void TakeWord::takeNow() {
    QString err;
    const QString word = normalizeTaken(grabSelection(&err));
    if (word.isEmpty()) {
        showCard(QStringLiteral("取词"), err.isEmpty() ? QStringLiteral("没取到英文单词") : err);
        return;
    }
    QString body;
    if (m_dict && m_dict->isOpen()) {
        if (const auto entry = m_dict->lookup(word))
            body = *entry;
    }
    if (body.isEmpty())
        body = QStringLiteral("离线词典里没有 “%1”。\n整句翻译请去「翻译」页。").arg(word);
    showCard(word, body);
    Speaker::speak(word);
}

void TakeWord::showCard(const QString& word, const QString& text) {
    if (!m_card) {
        m_card = new QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint |
                                          Qt::WindowStaysOnTopHint);
        m_card->setObjectName(QStringLiteral("takeCard"));
        m_card->setStyleSheet(QStringLiteral(
            "#takeCard { background: #ffffff; border: 1px solid #d8dce5; border-radius: 14px; }"
            "QLabel#takeWord { font-size: 21px; font-weight: 700; color: #1f2329; }"
            "QLabel#takeText { font-size: 13px; color: #333a42; }"
            "QPushButton { padding: 5px 12px; font-size: 12px; border-radius: 7px;"
            " background: #ffffff; border: 1px solid #d7dae0; color: #5b6470; }"
            "QPushButton:hover { background: #f0f2f5; }"));
        auto* lay = new QVBoxLayout(m_card);
        lay->setContentsMargins(16, 14, 16, 12);
        lay->setSpacing(8);

        auto* row = new QHBoxLayout;
        m_wordLabel = new QLabel(m_card);
        m_wordLabel->setObjectName(QStringLiteral("takeWord"));
        auto* speak = new QPushButton(QStringLiteral("朗读"), m_card);
        auto* close = new QPushButton(QStringLiteral("关闭"), m_card);
        row->addWidget(m_wordLabel, 1);
        row->addWidget(speak);
        row->addWidget(close);
        lay->addLayout(row);

        m_bodyLabel = new QLabel(m_card);
        m_bodyLabel->setObjectName(QStringLiteral("takeText"));
        m_bodyLabel->setWordWrap(true);
        m_bodyLabel->setMaximumHeight(200);
        m_bodyLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
        lay->addWidget(m_bodyLabel);

        m_card->setFixedWidth(400);
        connect(speak, &QPushButton::clicked, m_card, [this]() {
            Speaker::speak(m_wordLabel->text());
        });
        connect(close, &QPushButton::clicked, m_card, [this]() { hideCard(); });
    }

    m_wordLabel->setText(word);
    m_bodyLabel->setText(text);
    m_card->adjustSize();

    const QPoint at = QCursor::pos();
    const QRect screen = QGuiApplication::primaryScreen()
                             ? QGuiApplication::primaryScreen()->availableGeometry()
                             : QRect(0, 0, 1280, 720);
    int x = at.x() + 14;
    int y = at.y() + 20;
    if (x + m_card->width() > screen.right())
        x = qMax(screen.left(), screen.right() - m_card->width() - 8);
    if (y + m_card->height() > screen.bottom())
        y = qMax(screen.top(), at.y() - m_card->height() - 12);
    m_card->move(x, y);
    m_card->show();
    m_card->raise();
    QTimer::singleShot(15000, m_card, [this]() { hideCard(); });
}

void TakeWord::hideCard() {
    if (m_card && m_card->isVisible())
        m_card->hide();
}
