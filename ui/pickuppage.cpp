#include "pickuppage.h"
#include "orderservice.h"

#include <QFont>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QLabel>
#include <QPushButton>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>
#include <exception>

PickupPage::PickupPage(const AuthService& auth, OrderService& orders,
                       QWidget* parent)
    : QWidget(parent),
      auth(auth),
      orders(orders),
      message(new QLabel(this)),
      table(new QTableWidget(0, 4, this)),
      markPickedUpButton(new QPushButton(tr("Mark as Picked Up"), this))
{
    setObjectName("PickupPage");
    auto* layout = new QVBoxLayout(this);
    auto* heading = new QHBoxLayout;
    auto* title = new QLabel(tr("Orders ready for pickup"), this);
    QFont titleFont = title->font();
    titleFont.setPointSize(18);
    titleFont.setBold(true);
    title->setFont(titleFont);
    auto* refreshButton = new QPushButton(tr("Refresh"), this);
    refreshButton->setObjectName("pickupRefreshButton");
    auto* signOutButton = new QPushButton(tr("Sign out"), this);
    signOutButton->setObjectName("pickupSignOutButton");
    heading->addWidget(title);
    heading->addStretch();
    heading->addWidget(refreshButton);
    heading->addWidget(signOutButton);
    layout->addLayout(heading);

    message->setTextFormat(Qt::PlainText);
    message->setWordWrap(true);
    layout->addWidget(message);

    table->setObjectName("pickupTable");
    table->setHorizontalHeaderLabels({tr("Order"), tr("Customer"), tr("Items"), tr("Placed")});
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    table->setColumnWidth(1, 180);
    layout->addWidget(table);
    markPickedUpButton->setObjectName("markPickedUpButton");
    markPickedUpButton->setEnabled(false);
    layout->addWidget(markPickedUpButton, 0, Qt::AlignRight);

    connect(refreshButton, &QPushButton::clicked, this, &PickupPage::refresh);
    connect(signOutButton, &QPushButton::clicked, this, &PickupPage::signOutRequested);
    connect(table, &QTableWidget::itemSelectionChanged, this, [this] {
        markPickedUpButton->setEnabled(!table->selectedItems().isEmpty());
    });
    connect(markPickedUpButton, &QPushButton::clicked,
            this, &PickupPage::markSelectedOrderPickedUp);
}

void PickupPage::markSelectedOrderPickedUp()
{
    const auto rows = table->selectionModel()->selectedRows();
    if (rows.isEmpty()) return;
    const int number = table->item(rows.first().row(), 0)->text().toInt();
    try {
        orders.markOrderPickedUp(auth, number);
        refresh();
    }
    catch (const std::exception& error) {
        refresh();
        message->setText(QString::fromUtf8(error.what()));
        message->show();
    }
}

void PickupPage::refresh()
{
    clear();
    try {
        const auto ready = orders.getPickupOrders(auth);
        message->setText(ready.empty() ? tr("No orders ready for pickup.") : QString());
        message->setVisible(ready.empty());
        table->setRowCount(static_cast<int>(ready.size()));
        for (int row = 0; row < table->rowCount(); ++row) {
            const auto& order = ready[row];
            QStringList items;
            for (const auto& item : order.items) {
                items.append(tr("%1 x %2").arg(item.quantity).arg(QString::fromStdString(item.name)));
            }
            table->setItem(row, 0, new QTableWidgetItem(QString::number(order.orderNumber)));
            table->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(order.customerName)));
            table->setItem(row, 2, new QTableWidgetItem(items.join('\n')));
            table->setItem(row, 3, new QTableWidgetItem(QString::fromStdString(order.placedAt)));
        }
        table->resizeRowsToContents();
    }
    catch (const std::exception& error) {
        message->setText(QString::fromUtf8(error.what()));
        message->show();
    }
}

void PickupPage::clear()
{
    table->setRowCount(0);
    markPickedUpButton->setEnabled(false);
    message->clear();
    message->hide();
}
