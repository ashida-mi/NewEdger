#include <QApplication>
#include <QFontDatabase>
#include <QTimer>
#include <QProcessEnvironment>
#include <QDir>

#include "gui/mainwindow.h"
#include "gui/loadingscreen.h" // Including the loading screen component

#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#endif

MainWindow* g_mainWindow = nullptr;

int main(int argc, char *argv[])
{
    // QApplication の前に環境変数を設定する ログの時間の形式を指定
    //qputenv("QT_MESSAGE_PATTERN", "%{time hh:mm:ss.zzz} [%{type}] %{message}");

    // Set environment variables as in Python code using qputenv.
    qputenv("QT_LOGGING_RULES", "qt.qpa.*=false");
    qputenv("QT_SCALE_FACTOR", "1");
    qputenv("QT_AUTO_SCREEN_SCALE_FACTOR", "1");
    qputenv("QT_SCREEN_SCALE_FACTORS", "1");

    QApplication app(argc, argv);

    // Create VCA-Data directory if it doesn't exist.
    QDir dir(QCoreApplication::applicationDirPath() + "/VCA-Data");
    if (!dir.exists()) {
        dir.mkpath(".");
    }

    int fontId = QFontDatabase::addApplicationFont(":/fonts/Meiryo.ttf");
    if (fontId != -1) {
        QString fontFamily = QFontDatabase::applicationFontFamilies(fontId).at(0);
        app.setFont(QFont(fontFamily, 12));
    }
    QFile qssFile("./assets/qss/main.qss");
    qssFile.open(QIODevice::ReadOnly);
    app.setStyleSheet(qssFile.readAll());

    MainWindow mainWindow;
    g_mainWindow = &mainWindow;
    LoadingScreen loading_screen;
    loading_screen.show();
    // Execute the application after the timers are set
    QTimer::singleShot(1300, &loading_screen, SLOT(close()));
    QTimer::singleShot(1300, &mainWindow, SLOT(show()));
    return app.exec();
}
