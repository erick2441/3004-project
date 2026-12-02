#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "loginpage.h"
#include "dashboardpage.h"
#include "menupage.h"
#include "orderqueuepage.h"
#include "pickuppage.h"
#include "managermenupage.h"

#include <QAction>
#include <QMenu>
#include <QMenuBar>
#include <QScreen>
#include <QTimer>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    //loads saved data, creates the shared-service pages, and connects navigation and sign-out
    ui->setupUi(this);

    //restores the menu, accounts, and orders saved in the database
    orderService.attachDatabase(database);
    authService.attachDatabase(database);
    users = database.loadUsers();
    for (const auto& user : users) {
        authService.addUser(*user);
        Customer* customer = dynamic_cast<Customer*>(user.get());
        if (customer) orderService.registerCustomer(*customer);
    }
    orderService.loadOrders();

    auto *loginPage = new LoginPage(authService, this);
    auto *customerDashboard = new CustomerDashboard(authService, orderService, this);
    auto *orderPage = new OrderPage(authService, orderService, this);
    auto *orderQueuePage = new OrderQueuePage(authService, orderService, this);
    auto *pickupPage = new PickupPage(authService, orderService, this);
    auto *managerMenuPage = new ManagerMenuPage(authService, orderService, this);

    ui->pageStack->addWidget(loginPage);
    ui->pageStack->addWidget(customerDashboard);
    ui->pageStack->addWidget(orderPage);
    ui->pageStack->addWidget(orderQueuePage);
    ui->pageStack->addWidget(pickupPage);
    ui->pageStack->addWidget(managerMenuPage);
    ui->pageStack->setCurrentWidget(loginPage);

    connect(loginPage, &LoginPage::customerLoginSucceeded,
            this, [this, customerDashboard, orderQueuePage]() {
        //clears the kitchen view and opens the refreshed customer dashboard after customer login
        orderQueuePage->clear();
        customerDashboard->refresh();
        ui->pageStack->setCurrentWidget(customerDashboard);
    });

    connect(loginPage, &LoginPage::kitchenLoginSucceeded,
            this, [this, orderQueuePage]() {
        //refreshes and opens the kitchen queue after a successful kitchen login
        orderQueuePage->refresh();
        ui->pageStack->setCurrentWidget(orderQueuePage);
    });

    connect(loginPage, &LoginPage::cashierLoginSucceeded, this, [this, pickupPage]() {
        pickupPage->refresh();
        ui->pageStack->setCurrentWidget(pickupPage);
    });

    connect(loginPage, &LoginPage::managerLoginSucceeded, this, [this, managerMenuPage]() {
        managerMenuPage->refresh();
        ui->pageStack->setCurrentWidget(managerMenuPage);
    });

    connect(customerDashboard, &CustomerDashboard::orderPageRequested,
            this, [this, orderPage]() {
        //refreshes and opens the menu page when the customer requests it
        orderPage->refresh();
        ui->pageStack->setCurrentWidget(orderPage);
    });

    connect(orderPage, &OrderPage::backRequested,
            this, [this, customerDashboard]() {
        //refreshes and opens the customer dashboard when the menu's back action is used
        customerDashboard->refresh();
        ui->pageStack->setCurrentWidget(customerDashboard);
    });

    connect(orderPage, &OrderPage::orderPlaced,
            this, [this, customerDashboard](int) {
        //refreshes and opens the customer dashboard after an order is placed
        customerDashboard->refresh();
        ui->pageStack->setCurrentWidget(customerDashboard);
    });



    const auto signOut = [this, loginPage, customerDashboard, orderPage,
                          orderQueuePage, pickupPage, managerMenuPage]() {
        //logs out, clears drafts and page displays, and returns to login while retaining submitted orders
        authService.logout();
        orderPage->clear();
        customerDashboard->clear();
        orderQueuePage->clear();
        pickupPage->clear();
        managerMenuPage->clear();
        loginPage->clear();
        ui->pageStack->setCurrentWidget(loginPage);
    };
    connect(orderQueuePage, &OrderQueuePage::signOutRequested, this, signOut);
    connect(pickupPage, &PickupPage::signOutRequested, this, signOut);
    connect(managerMenuPage, &ManagerMenuPage::signOutRequested, this, signOut);

    connect(customerDashboard, &CustomerDashboard::signOutRequested, this, signOut
    );

    QMenu *sessionMenu = nullptr;
    for (QAction *action : menuBar()->actions()) {
        QMenu *menu = action->menu();
        if (menu && menu->title().remove('&').compare("Session", Qt::CaseInsensitive) == 0) {
            sessionMenu = menu;
            break;
        }
    }
    if (!sessionMenu) sessionMenu = menuBar()->addMenu(tr("Session"));
    QAction *signOutAction = sessionMenu->addAction(tr("Sign out"));
    signOutAction->setObjectName("returnToLoginAction");
    connect(signOutAction, &QAction::triggered, this, signOut);

    QTimer::singleShot(0, this, [this]() {
        //centers the main window on its screen unless it is maximized or fullscreen
        if (isMaximized() || isFullScreen()) return;
        QScreen *currentScreen = screen();
        if (!currentScreen) return;
        QRect windowFrame = frameGeometry();
        windowFrame.moveCenter(currentScreen->availableGeometry().center());
        move(windowFrame.topLeft());
    });
}

MainWindow::~MainWindow() = default;
