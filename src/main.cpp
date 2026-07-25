/*
    main.cpp
    Starts the Qt application and opens the fixed-size game window.
*/

#include <QApplication>
#include <QColor>
#include <QDir>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QPainter>
#include <QPixmap>
#include <QSplashScreen>
#include <QTimer>
#include "MainWindow.h"

namespace
{
QPixmap createStartupSplash()
{
    QPixmap splash(720, 540);
    splash.fill(QColor(6, 10, 15));

    QPainter painter(&splash);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QString imagePath = QDir(QCoreApplication::applicationDirPath())
                                  .filePath(QStringLiteral("assets/ui/loading_snow_leopard.png"));
    const QPixmap source(imagePath);
    if (!source.isNull()) {
        painter.drawPixmap(splash.rect(),
                           source.scaled(splash.size(), Qt::IgnoreAspectRatio,
                                         Qt::SmoothTransformation));
    }

    QLinearGradient shade(0, 0, 0, splash.height());
    shade.setColorAt(0.0, QColor(0, 0, 0, 150));
    shade.setColorAt(0.28, QColor(0, 0, 0, 12));
    shade.setColorAt(0.64, QColor(0, 0, 0, 5));
    shade.setColorAt(1.0, QColor(0, 0, 0, 190));
    painter.fillRect(splash.rect(), shade);

    painter.setPen(QColor(235, 190, 76));
    QFont titleFont(QStringLiteral("Cinzel"), 28, QFont::Bold);
    titleFont.setLetterSpacing(QFont::AbsoluteSpacing, 2.0);
    painter.setFont(titleFont);
    painter.drawText(QRect(40, 42, splash.width() - 80, 55),
                     Qt::AlignCenter, QStringLiteral("GAULEY KO BYATHA"));

    painter.setPen(QColor(226, 217, 186));
    painter.setFont(QFont(QStringLiteral("Georgia"), 12, QFont::Normal));
    painter.drawText(QRect(40, 101, splash.width() - 80, 30),
                     Qt::AlignCenter, QStringLiteral("A Himalayan journey of memory and spirit"));

    painter.setPen(QColor(240, 215, 135));
    painter.setFont(QFont(QStringLiteral("Georgia"), 10, QFont::Bold));
    painter.drawText(QRect(40, splash.height() - 58, splash.width() - 80, 24),
                     Qt::AlignCenter, QStringLiteral("Preparing the mountain paths..."));

    painter.setPen(QPen(QColor(235, 190, 76, 145), 2));
    painter.drawLine(230, splash.height() - 25, 490, splash.height() - 25);
    return splash;
}
}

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

    QSplashScreen startupSplash(createStartupSplash(), Qt::WindowStaysOnTopHint);
    startupSplash.show();
    app.processEvents();

    MainWindow window;
    window.showFullScreen();
    QTimer::singleShot(120, &startupSplash, [&startupSplash, &window]() {
        startupSplash.finish(&window);
    });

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
