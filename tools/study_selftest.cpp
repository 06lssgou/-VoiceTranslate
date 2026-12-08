// Developer self-test for StudyStore. Not shipped with the installer.
#include "StudyStore.h"

#include <QCoreApplication>
#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTextStream>

namespace {
int g_failures = 0;

void check(bool ok, const QString& what) {
    QTextStream(stdout) << (ok ? "PASS " : "FAIL ") << what << '\n';
    if (!ok)
        ++g_failures;
}
} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    const QString dict = QStringLiteral(DICT_PATH);
    const QString examples = QStringLiteral(EXAMPLES_PATH);
    Q_UNUSED(examples);

    QTemporaryDir tmp;
    const QString db1 = tmp.filePath(QStringLiteral("progress1.db"));
    const QString db2 = tmp.filePath(QStringLiteral("progress2.db"));
    const QString backup = tmp.filePath(QStringLiteral("backup.json"));

    {
        StudyStore store;
        check(store.open(dict, db1), "store opens");
        check(store.isOpen(), "store reports open");

        check(store.beepEnabled(), "beep defaults on");
        check(store.setBeepEnabled(false), "beep can be turned off");
        check(!store.beepEnabled(), "beep persisted off");

        check(store.setVoiceName(QStringLiteral("Microsoft David - Chinese (Simplified)")),
              "voice name saved");
        check(store.setVoiceRate(3), "voice rate saved");
        check(store.voiceRate() == 3, "voice rate read back");

        // example sentence
        const auto words = store.buildQueue();
        check(!words.isEmpty(), "queue has words");
        int withExamples = 0;
        for (int i = 0; i < qMin(40, words.size()); ++i) {
            const auto ex = store.exampleFor(words.at(i).word);
            if (!ex.en.isEmpty() && !ex.zh.isEmpty())
                ++withExamples;
        }
        QTextStream(stdout) << "INFO examples found in first 40 cards: " << withExamples << '\n';
        check(withExamples > 0, "example sentences available");

        // word forms
        WordEntry go = store.entryFor(QStringLiteral("go"));
        QTextStream(stdout) << "INFO go exchange: " << go.exchange << '\n';
        check(!StudyStore::describeExchange(go.exchange).isEmpty(), "word forms described");

        // study some words, then check-ins and wrong words
        for (int i = 0; i < qMin(6, words.size()); ++i)
            store.grade(words.at(i).word, i % 3);
        check(store.studiedCount() > 0, "grading records progress");

        check(store.recordCheckin(), "check-in recorded");
        check(store.streak() >= 1, "streak counts today");
        check(store.checkinDays().size() == 1, "one check-in day stored");

        // export
        const QJsonObject data = store.exportProgress();
        check(!data.isEmpty(), "export produces json");
        check(data.value(QStringLiteral("progress")).toArray().size() > 0,
              "export contains progress");
        QFile f(backup);
        check(f.open(QIODevice::WriteOnly), "backup file writable");
        f.write(QJsonDocument(data).toJson());
        f.close();
        check(data.value(QStringLiteral("settings")).toObject().contains(
                  QStringLiteral("beep")),
              "export contains settings");
    }

    // import into a fresh database
    {
        StudyStore fresh;
        check(fresh.open(dict, db2), "second store opens");
        check(fresh.studiedCount() == 0, "second store starts empty");
        check(fresh.beepEnabled(), "second store has default beep on");

        QFile f(backup);
        f.open(QIODevice::ReadOnly);
        const QJsonObject data = QJsonDocument::fromJson(f.readAll()).object();
        f.close();
        QString error;
        const bool imported = fresh.importProgress(data, &error);
        QTextStream(stdout) << "INFO import error len=" << error.size() << "\n";
        check(imported, "import succeeds: " + error);
        check(fresh.studiedCount() > 0, "import restored progress");
        check(!fresh.beepEnabled(), "import restored beep setting");
        check(fresh.streak() >= 1, "import restored check-ins");
        check(fresh.voiceRate() == 3, "import restored voice rate");
    }

    // a non-backup file must be rejected
    {
        StudyStore s;
        s.open(dict, db2);
        QString error;
        QJsonObject bogus;
        bogus.insert(QStringLiteral("app"), QStringLiteral("Other"));
        check(!s.importProgress(bogus, &error), "foreign json rejected");
    }

    QTextStream(stdout) << (g_failures == 0 ? "ALL PASS" : "FAILURES: ") << g_failures << '\n';
    return g_failures == 0 ? 0 : 1;
}
