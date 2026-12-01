#ifndef MANAGERMENUPAGE_H
#define MANAGERMENUPAGE_H

#include <QWidget>

class AuthService;
class OrderService;
class QLabel;
class QLineEdit;
class QPushButton;
class QTreeWidget;

class ManagerMenuPage : public QWidget
{
    Q_OBJECT

public:
    ManagerMenuPage(const AuthService& auth, OrderService& orders, QWidget* parent = nullptr);
    void refresh();
    void clear();

signals:
    void signOutRequested();

private:
    void updatePriceEditor();
    void savePrice();

    const AuthService& auth;
    OrderService& orders;
    QTreeWidget* menu;
    QLineEdit* price;
    QPushButton* save;
    QLabel* message;
};

#endif
