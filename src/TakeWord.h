#pragma once

#include <QAbstractNativeEventFilter>
#include <QObject>

#include "Dictionary.h"

class QAbstractNativeEventFilter;
class QLabel;
class QWidget;

// 全局取词：在别的软件里选中单词按热键，复制→离线词典→悬浮释义卡片。
// Uses RegisterHotKey + clipboard only (no global keyboard hooks).
class TakeWord : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
public:
    TakeWord(Dictionary* dict, QObject* parent = nullptr);
    ~TakeWord() override;

    // Re-register with a new sequence; empty or failure leaves it disabled.
    void setHotkey(const QString& portableSeq);
    bool enabled() const { return m_registered; }
    QString error() const { return m_error; }

    // Same path as the hotkey, callable from inside the app.
    void takeNow();

signals:
    void stateChanged();

private:
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;
    bool registerHotkey(const QString& portableSeq);
    void unregister();
    void showCard(const QString& word, const QString& text);
    void hideCard();

    Dictionary* m_dict = nullptr;
    QWidget* m_sink = nullptr; // hidden window owning the hot key
    QWidget* m_card = nullptr;
    QLabel* m_wordLabel = nullptr;
    QLabel* m_bodyLabel = nullptr;
    int m_hotId = 0xBEEF;
    bool m_registered = false;
    bool m_filterInstalled = false;
    QString m_error;
    QString m_hotkey;
};
