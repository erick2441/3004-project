#ifndef PICKUPPAGE_H
#define PICKUPPAGE_H

#include <QWidget>

class AuthService;
class OrderService;
class QLabel;
class QPushButton;
class QTableWidget;

class PickupPage : public QWidget
{
    Q_OBJECT

public:
    explicit PickupPage(const AuthService& auth, OrderService& orders,
                        QWidget* parent = nullptr);

    void refresh();
    void clear();

signals:
    void signOutRequested();

private:
    const AuthService& auth;
    OrderService& orders;
    QLabel* message;
    QTableWidget* table;
    QPushButton* markPickedUpButton;

    void markSelectedOrderPickedUp();
};

#endif
