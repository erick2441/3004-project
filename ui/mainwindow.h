#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QScreen>
#include <QTimer>
#include <memory>
#include <vector>
#include "database.h"
#include "defaultuser.h"
#include "authservice.h"
#include "orderservice.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    std::unique_ptr<Ui::MainWindow> ui;
    Database database;
    std::vector<std::unique_ptr<DefaultUser>> users;
    AuthService authService;
    OrderService orderService;
};
#endif
