#pragma once

#include <QList>
#include <QWidget>

#include "Dictionary.h"
#include "StudyStore.h"

class QPlainTextEdit;
class QPushButton;
class QLabel;
class QTimer;
class QStackedWidget;
class Translator;
class AudioRecorder;
class SpeechRecognizer;
class StudyPage;
class QuizPage;
class SentencePage;
class ListenPage;
class EstimatePage;
class Hotkeys;
class TakeWord;

class MainWindow : public QWidget {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

    void goPage(int index);

protected:
    void showEvent(QShowEvent* event) override;

private slots:
    void onTranslateClicked();
    void onMicClicked();
    void onTranscribed(const QString& text);
    void onTranslateFinished(const QString& text);
    void onTranslateFailed(const QString& error);
    void onModelLoaded();

private:
    void setStatus(const QString& text, bool error = false);
    void translateCurrentInput();
    static QString detectLanguage(const QString& text);
    void startRecording();
    void stopAndTranscribe();
    void buildPages(QWidget* translatePage);
    void applyStyle();
    void syncTakeHotkey();

    QPlainTextEdit* m_input = nullptr;
    QPlainTextEdit* m_output = nullptr;
    QPushButton* m_micBtn = nullptr;
    QPushButton* m_translateBtn = nullptr;
    QLabel* m_status = nullptr;
    QTimer* m_levelTimer = nullptr;

    Translator* m_translator = nullptr;
    AudioRecorder* m_recorder = nullptr;
    SpeechRecognizer* m_recognizer = nullptr;
    Dictionary m_dict;
    StudyStore m_study;
    Hotkeys* m_hotkeys = nullptr;
    TakeWord* m_take = nullptr;
    StudyPage* m_studyPage = nullptr;
    QuizPage* m_quizPage = nullptr;
    SentencePage* m_sentencePage = nullptr;
    ListenPage* m_listenPage = nullptr;
    EstimatePage* m_estimatePage = nullptr;
    QStackedWidget* m_stack = nullptr;
    QPushButton* m_navTranslate = nullptr;
    QPushButton* m_navStudy = nullptr;
    QPushButton* m_navQuiz = nullptr;
    QPushButton* m_navSentence = nullptr;
    QPushButton* m_navListen = nullptr;
    QPushButton* m_navEstimate = nullptr;
    QList<QPushButton*> m_navs;
    bool m_modelReady = false;
    bool m_studyOpen = false;
};
