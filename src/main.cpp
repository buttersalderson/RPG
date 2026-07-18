/*
    main.cpp
    Starts the Qt application and opens the fixed-size game window.
*/

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QTimer>
#include "MainWindow.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("Gauley Ko Byatha"));
    QCoreApplication::setApplicationName(QStringLiteral("GauleyKoByatha"));

    const QString bundledCinzel = QDir(QCoreApplication::applicationDirPath())
                                      .filePath(QStringLiteral("assets/fonts/Cinzel-Variable.ttf"));
    if (QFileInfo::exists(bundledCinzel)) QFontDatabase::addApplicationFont(bundledCinzel);

    // Qt's offscreen/minimal platforms do not always enumerate Windows fonts.
    // Register the same families used by the UI explicitly so automated
    // screenshots render real text instead of missing-glyph boxes.
    const QDir fontDir(QDir(qEnvironmentVariable("WINDIR", QStringLiteral("C:/Windows")))
                           .filePath(QStringLiteral("Fonts")));
    for (const QString &fontFile : {QStringLiteral("GARA.TTF"), QStringLiteral("GARABD.TTF"),
                                    QStringLiteral("GARAIT.TTF"), QStringLiteral("GARABI.TTF"),
                                    QStringLiteral("georgia.ttf"), QStringLiteral("georgiab.ttf"),
                                    QStringLiteral("arial.ttf"), QStringLiteral("arialbd.ttf"),
                                    QStringLiteral("Nirmala.ttc")}) {
        const QString path = fontDir.filePath(fontFile);
        if (QFileInfo::exists(path)) QFontDatabase::addApplicationFont(path);
    }

    MainWindow window;
    window.show();

    // Optional offscreen visual QA hook used by the build workflow. It has no
    // effect during normal play.
    const QString capturePath = qEnvironmentVariable("GAULEY_CAPTURE_PATH");
    const QString captureScene = qEnvironmentVariable("GAULEY_CAPTURE_SCENE");
    if (!capturePath.isEmpty()) {
        QTimer::singleShot(180, &window, [&window, capturePath, captureScene]() {
            const auto pressKey = [&window](int key) {
                QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
                QApplication::sendEvent(window.centralWidget(), &event);
            };
            int captureDelayMs = 80;
            if (captureScene.compare(QStringLiteral("creator"), Qt::CaseInsensitive) == 0) {
                pressKey(Qt::Key_Return);
            } else if (captureScene.compare(QStringLiteral("settings"), Qt::CaseInsensitive) == 0) {
                for (int i = 0; i < 3; ++i) pressKey(Qt::Key_Down);
                pressKey(Qt::Key_Return);
            } else if (captureScene.compare(QStringLiteral("overworld"), Qt::CaseInsensitive) == 0) {
                pressKey(Qt::Key_Return);
                for (int i = 0; i < 5; ++i) pressKey(Qt::Key_Down);
                pressKey(Qt::Key_Return);
                captureDelayMs = 850;
            } else if (captureScene.compare(QStringLiteral("worldlife"), Qt::CaseInsensitive) == 0) {
                pressKey(Qt::Key_Return);
                for (int i = 0; i < 5; ++i) pressKey(Qt::Key_Down);
                pressKey(Qt::Key_Return);
                QTimer::singleShot(700, &window, [pressKey]() {
                    for (int i = 0; i < 10; ++i) pressKey(Qt::Key_Z);
                });
                captureDelayMs = 2200;
            } else if (captureScene.compare(QStringLiteral("worldscene"), Qt::CaseInsensitive) == 0) {
                pressKey(Qt::Key_Return);
                for (int i = 0; i < 5; ++i) pressKey(Qt::Key_Down);
                pressKey(Qt::Key_Return);
                // Dismiss the three-line arrival narration after the scene
                // transition, spacing skip/advance presses like real input.
                for (int i = 0; i < 6; ++i) {
                    QTimer::singleShot(900 + i * 130, &window, [pressKey]() {
                        pressKey(Qt::Key_Z);
                    });
                }
                captureDelayMs = 1850;
            } else if (captureScene.compare(QStringLiteral("journal"), Qt::CaseInsensitive) == 0) {
                pressKey(Qt::Key_Return);
                for (int i = 0; i < 5; ++i) pressKey(Qt::Key_Down);
                pressKey(Qt::Key_Return);
                QTimer::singleShot(700, &window, [pressKey]() {
                    for (int i = 0; i < 8; ++i) pressKey(Qt::Key_Z);
                    pressKey(Qt::Key_Q);
                });
                captureDelayMs = 1100;
            }
            QTimer::singleShot(captureDelayMs, &window, [&window, capturePath]() {
                window.centralWidget()->grab().save(capturePath);
                QApplication::quit();
            });
        });
    }
    return app.exec();
}
