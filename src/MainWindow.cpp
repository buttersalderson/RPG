/*
    MainWindow.cpp
    Creates the game window. Do not use setFixedSize here because
    fullscreen and scaled window mode need the window to resize.
*/

#include "MainWindow.h"
#include "GameWidget.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_gameWidget(new GameWidget(this))
{
    setWindowTitle(QStringLiteral("Gauley Ko Byatha - गाउँलेको व्यथा"));
    setCentralWidget(m_gameWidget);
    setMinimumSize(800, 600);
    resize(800, 600);
}
