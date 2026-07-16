/*
    MainWindow.h
    Top-level window that owns the central GameWidget.
*/

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>

class GameWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override = default;

private:
    GameWidget *m_gameWidget;
};

#endif // MAINWINDOW_H
