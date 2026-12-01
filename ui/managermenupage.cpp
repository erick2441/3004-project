#include "managermenupage.h"
#include "orderservice.h"

#include <QFont>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QPushButton>
#include <QRegularExpression>
#include <QStringList>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <exception>

ManagerMenuPage::ManagerMenuPage(const AuthService& auth, OrderService& orders, QWidget* parent)
    : QWidget(parent), auth(auth), orders(orders), menu(new QTreeWidget(this)),
      price(new QLineEdit(this)), save(new QPushButton(tr("Save price"), this)),
      message(new QLabel(this))
{
    setObjectName("ManagerMenuPage");
    auto* layout = new QVBoxLayout(this);
    auto* heading = new QHBoxLayout;
    auto* title = new QLabel(tr("Manage menu"), this);
    QFont font = title->font();
    font.setPointSize(18);
    font.setBold(true);
    title->setFont(font);
    auto* signOut = new QPushButton(tr("Sign out"), this);
    signOut->setObjectName("managerSignOutButton");
    heading->addWidget(title);
    heading->addStretch();
    heading->addWidget(signOut);
    layout->addLayout(heading);

    menu->setObjectName("managerMenuTree");
    menu->setHeaderLabels({tr("Menu item"), tr("Price"), tr("Required ingredients")});
    menu->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    menu->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    menu->setEditTriggers(QAbstractItemView::NoEditTriggers);
    menu->setAlternatingRowColors(true);
    layout->addWidget(menu);

    auto* editor = new QHBoxLayout;
    auto* priceLabel = new QLabel(tr("New price ($)"), this);
    priceLabel->setBuddy(price);
    price->setObjectName("menuPriceEdit");
    price->setPlaceholderText(tr("0.00"));
    price->setMaximumWidth(160);
    save->setObjectName("saveMenuPriceButton");
    editor->addWidget(priceLabel);
    editor->addWidget(price);
    editor->addWidget(save);
    editor->addStretch();
    layout->addLayout(editor);
    message->setObjectName("managerMenuMessage");
    message->setTextFormat(Qt::PlainText);
    message->setWordWrap(true);
    layout->addWidget(message);

    connect(signOut, &QPushButton::clicked, this, &ManagerMenuPage::signOutRequested);
    connect(menu, &QTreeWidget::currentItemChanged, this, &ManagerMenuPage::updatePriceEditor);
    connect(save, &QPushButton::clicked, this, &ManagerMenuPage::savePrice);
    connect(price, &QLineEdit::returnPressed, this, &ManagerMenuPage::savePrice);
    clear();
}

void ManagerMenuPage::clear()
{
    menu->clear();
    updatePriceEditor();
}

void ManagerMenuPage::refresh()
{
    clear();
    try {
        QMap<QString, QTreeWidgetItem*> categories;
        for (const auto& item : orders.getManagedMenu(auth)) {
            const QString categoryName = QString::fromStdString(item.category);
            auto*& category = categories[categoryName];
            if (!category) {
                category = new QTreeWidgetItem(menu, {categoryName});
                category->setFirstColumnSpanned(true);
                category->setFlags(category->flags() & ~Qt::ItemIsSelectable);
            }
            QStringList ingredients;
            for (const auto& ingredient : item.ingredients) {
                ingredients.append(tr("%1 %2 %3").arg(ingredient.quantity)
                    .arg(QString::fromStdString(ingredient.unit), QString::fromStdString(ingredient.name)));
            }
            const QString amount = QString::number(item.priceCents / 100.0, 'f', 2);
            auto* row = new QTreeWidgetItem(category, {QString::fromStdString(item.name),
                                                       "$" + amount, ingredients.join('\n')});
            row->setData(0, Qt::UserRole, item.menuItemId);
            row->setData(1, Qt::UserRole, amount);
        }
        menu->expandAll();
    }
    catch (const std::exception& error) {
        message->setText(QString::fromUtf8(error.what()));
    }
}

void ManagerMenuPage::updatePriceEditor()
{
    const auto* row = menu->currentItem();
    const bool hasItem = row && row->data(0, Qt::UserRole).isValid();
    price->setEnabled(hasItem);
    save->setEnabled(hasItem);
    price->setText(hasItem ? row->data(1, Qt::UserRole).toString() : QString());
    message->clear();
}

void ManagerMenuPage::savePrice()
{
    auto* row = menu->currentItem();
    if (!row || !row->data(0, Qt::UserRole).isValid()) return;

    static const QRegularExpression amountPattern(R"(\A(?:[0-9]+(?:\.[0-9]{1,2})?|\.[0-9]{1,2})\z)");
    const QString input = price->text().trimmed();
    if (!amountPattern.match(input).hasMatch()) {
        message->setText(tr("Enter a price with at most two decimal places."));
        return;
    }
    const QString whole = input.section('.', 0, 0);
    const QString fractional = input.section('.', 1, 1).leftJustified(2, '0');
    bool valid = false;
    const int cents = (whole + fractional).toInt(&valid);
    if (!valid || cents <= 0) {
        message->setText(tr("Enter a positive price within the supported range."));
        return;
    }
    try {
        orders.changeMenuItemPrice(auth, row->data(0, Qt::UserRole).toInt(), cents);
        const QString amount = QString::number(cents / 100.0, 'f', 2);
        row->setText(1, "$" + amount);
        row->setData(1, Qt::UserRole, amount);
        price->setText(amount);
        message->setText(tr("Price saved."));
    }
    catch (const std::exception& error) {
        message->setText(QString::fromUtf8(error.what()));
    }
}
