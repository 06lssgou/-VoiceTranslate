#include "MainWindow.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QMessageBox>
#include <QStandardPaths>
#include <QTimer>

static void logToFile(QtMsgType, const QMessageLogContext&, const QString& msg) {
    QFile f(QCoreApplication::applicationDirPath() + "/debug.log");
    if (f.open(QIODevice::Append | QIODevice::Text)) {
        f.write(QDateTime::currentDateTime().toString("HH:mm:ss.zzz ").toUtf8());
        f.write(msg.toUtf8());
        f.write("\n");
    }
}

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("VoiceTranslate"));
    qInstallMessageHandler(logToFile);

    // One instance only: two copies would write the same progress db.
    QLockFile lock(QDir(QStandardPaths::writableLocation(
                            QStandardPaths::TempLocation))
                       .filePath(QStringLiteral("VoiceTranslate.lock")));
    if (!lock.tryLock(100)) {
        QMessageBox::information(nullptr, QStringLiteral("英语学习"),
                                 QStringLiteral("程序已经在运行了，请切换到已打开的窗口。"));
        return 0;
    }

    MainWindow w;
    w.show();
    for (const QString& arg : app.arguments()) {
        if (arg.startsWith(QStringLiteral("--page="))) {
            const int page = arg.section(QLatin1Char('='), 1).toInt();
            QTimer::singleShot(600, [&w, page]() { w.goPage(page); });
        }
    }
    return app.exec();
}
