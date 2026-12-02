#ifndef DATABASE_H
#define DATABASE_H

#include <cmath>
#include <ctime>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <QDateTime>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QString>
#include <QVariant>

#include "admin.h"
#include "cafemenu.h"
#include "cashier.h"
#include "customer.h"
#include "kitchenstaff.h"
#include "manager.h"
#include "order.h"

class Database {
private:
    QSqlDatabase db;

    QSqlQuery run(const QString& sql, const QVariantList& values = {}) const {
        QSqlQuery query(db);
        query.prepare(sql);
        for (const QVariant& value : values) query.addBindValue(value);
        if (!query.exec()) {
            throw std::runtime_error("Database error: " + query.lastError().text().toStdString());
        }
        return query;
    }

    static int toCents(double dollars) { return static_cast<int>(std::llround(dollars * 100)); }
    static double toDollars(int cents) { return cents / 100.0; }
    static std::string str(const QSqlQuery& query, int column) {
        return query.value(column).toString().toStdString();
    }

    static QString formatTime(std::time_t time) {
        return QDateTime::fromSecsSinceEpoch(time).toString("yyyy-MM-dd:HH:mm");
    }
    static std::time_t parseTime(const QString& text) {
        return QDateTime::fromString(text, "yyyy-MM-dd:HH:mm").toSecsSinceEpoch();
    }

    static QString statusText(Order::Status status) {
        if (status == Order::Status::InProgress) return "In Progress";
        if (status == Order::Status::Completed) return "Completed";
        if (status == Order::Status::PickedUp) return "Picked Up";
        return "Cancelled";
    }
    static Order::Status parseStatus(const QString& text) {
        if (text == "In Progress") return Order::Status::InProgress;
        if (text == "Completed") return Order::Status::Completed;
        if (text == "Picked Up") return Order::Status::PickedUp;
        return Order::Status::Cancelled;
    }

    std::map<int, std::vector<IngredientRequirement>> loadRecipes() const {
        std::map<int, std::vector<IngredientRequirement>> recipes;
        QSqlQuery query = run("SELECT menu_item_id, ingredient_name, quantity_required, unit "
                              "FROM menu_item_ingredients ORDER BY rowid");
        while (query.next()) {
            recipes[query.value(0).toInt()].push_back(
                {str(query, 1), query.value(2).toInt(), str(query, 3)});
        }
        return recipes;
    }

public:
    explicit Database(const QString& path = "dragonEndPOS.sqlite3") {
        if (!QFile::exists(path)) {
            throw std::runtime_error("Could not find " + path.toStdString());
        }
        db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName(path);
        if (!db.open()) {
            throw std::runtime_error("Could not open the database.");
        }
    }

    ~Database() { db.close(); }

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    CafeMenu loadMenu() const {
        const auto recipes = loadRecipes();
        std::vector<MenuItem> items;
        QSqlQuery query = run("SELECT menu_item_id, name, category, price "
                              "FROM menu_items ORDER BY menu_item_id");
        while (query.next()) {
            const auto recipe = recipes.find(query.value(0).toInt());
            items.push_back(MenuItem(str(query, 1), str(query, 2),
                                     toCents(query.value(3).toDouble()),
                                     recipe == recipes.end()
                                         ? std::vector<IngredientRequirement>()
                                         : recipe->second));
        }
        return CafeMenu(items);
    }

    std::vector<std::unique_ptr<DefaultUser>> loadUsers() const {
        std::vector<std::unique_ptr<DefaultUser>> users;

        QSqlQuery customers = run("SELECT name, username, customer_id, email, home_address, "
                                  "loyalty_points_balance, account_credit "
                                  "FROM customers ORDER BY customer_id");
        while (customers.next()) {
            users.push_back(std::unique_ptr<DefaultUser>(new Customer(
                str(customers, 0), str(customers, 1), str(customers, 2),
                str(customers, 3), str(customers, 4),
                customers.value(5).toInt(), toCents(customers.value(6).toDouble()))));
        }

        QSqlQuery staff = run("SELECT name, username, staff_id, role FROM staff ORDER BY rowid");
        while (staff.next()) {
            const std::string name = str(staff, 0);
            const std::string username = str(staff, 1);
            const std::string staffId = str(staff, 2);
            const QString role = staff.value(3).toString();
            if (role == "Kitchen") {
                users.push_back(std::unique_ptr<DefaultUser>(new KitchenStaff(name, username, staffId)));
            } else if (role == "Cashier") {
                users.push_back(std::unique_ptr<DefaultUser>(new Cashier(name, username, staffId)));
            } else if (role == "Manager") {
                users.push_back(std::unique_ptr<DefaultUser>(new Manager(name, username, staffId)));
            } else {
                users.push_back(std::unique_ptr<DefaultUser>(new Admin(name, username, staffId)));
            }
        }
        return users;
    }

    std::vector<Order> loadOrders(int taxRatePercent) const {
        const auto recipes = loadRecipes();

        // the items of each order
        std::map<int, std::vector<OrderItem>> itemsByOrder;
        QSqlQuery itemQuery = run("SELECT oi.order_id, mi.name, oi.unit_price, oi.quantity, oi.menu_item_id "
                                  "FROM order_items oi JOIN menu_items mi ON mi.menu_item_id = oi.menu_item_id "
                                  "ORDER BY oi.order_id, oi.rowid");
        while (itemQuery.next()) {
            const auto recipe = recipes.find(itemQuery.value(4).toInt());
            itemsByOrder[itemQuery.value(0).toInt()].push_back(
                OrderItem(str(itemQuery, 1), toCents(itemQuery.value(2).toDouble()),
                          itemQuery.value(3).toInt(),
                          recipe == recipes.end() ? std::vector<IngredientRequirement>()
                                                  : recipe->second));
        }

        // the orders themselves
        std::vector<Order> orders;
        QSqlQuery query = run("SELECT o.order_id, c.username, c.name, o.order_date, o.source, o.status, "
                              "o.loyalty_points_used, o.account_credit_used "
                              "FROM orders o JOIN customers c ON c.customer_id = o.customer_id "
                              "LEFT JOIN order_queue q ON q.order_id = o.order_id "
                              "ORDER BY (q.queue_id IS NULL) DESC, q.queue_id, o.order_id");
        while (query.next()) {
            const int number = query.value(0).toInt();
            const Order::PurchaseType type = query.value(4).toString() == "Online"
                ? Order::PurchaseType::Online : Order::PurchaseType::InPerson;
            orders.push_back(Order(number, str(query, 1), str(query, 2), itemsByOrder[number],
                                   parseStatus(query.value(5).toString()), type,
                                   parseTime(query.value(3).toString()),
                                   query.value(6).toInt(), toCents(query.value(7).toDouble()),
                                   taxRatePercent));
        }
        return orders;
    }

    void saveNewOrder(const Order& order, int customerPoints, int customerCreditCents) {
        db.transaction();
        try {
            run("INSERT INTO orders (order_id, customer_id, order_date, source, status, total, "
                "loyalty_points_used, loyalty_points_earned, account_credit_used, "
                "account_credit_earned, amount_charged) "
                "VALUES (?, (SELECT customer_id FROM customers WHERE username = ?), ?, ?, ?, ?, ?, ?, ?, 0, ?)",
                {order.getOrderNumber(),
                 QString::fromStdString(order.getCustomerUsername()),
                 formatTime(order.getSubmittedAt()),
                 order.getPurchaseType() == Order::PurchaseType::Online ? "Online" : "In-Person",
                 statusText(order.getStatus()),
                 toDollars(order.getFinalPriceCents()),
                 order.getPointsRedeemed(),
                 order.getPointsEarned(),
                 toDollars(order.getAccountCreditUsedCents()),
                 toDollars(order.getAmountChargedCents())});

            for (const OrderItem& item : order.getItems()) {
                run("INSERT INTO order_items (order_id, menu_item_id, quantity, unit_price) "
                    "SELECT ?, menu_item_id, ?, ? FROM menu_items WHERE name = ?",
                    {order.getOrderNumber(), item.getQuantity(),
                     toDollars(item.getUnitPriceCents()), QString::fromStdString(item.getName())});
            }

            run("INSERT INTO order_queue (order_id) VALUES (?)", {order.getOrderNumber()});
            saveCustomerBalances(order.getCustomerUsername(), customerPoints, customerCreditCents);
            db.commit();
        } catch (...) {
            db.rollback();
            throw;
        }
    }

    void saveCompletedOrder(int orderNumber, const std::string& username, int customerPoints) {
        db.transaction();
        try {
            run("UPDATE orders SET status = 'Completed' WHERE order_id = ?", {orderNumber});
            run("DELETE FROM order_queue WHERE order_id = ?", {orderNumber});
            run("UPDATE customers SET loyalty_points_balance = ? WHERE username = ?",
                {customerPoints, QString::fromStdString(username)});
            db.commit();
        } catch (...) {
            db.rollback();
            throw;
        }
    }

    void saveCancelledOrder(int orderNumber, const std::string& username, int customerPoints,
                            int customerCreditCents, int creditReceivedCents) {
        db.transaction();
        try {
            run("UPDATE orders SET status = 'Cancelled', loyalty_points_earned = 0, "
                "account_credit_earned = ? WHERE order_id = ?",
                {toDollars(creditReceivedCents), orderNumber});
            run("DELETE FROM order_queue WHERE order_id = ?", {orderNumber});
            saveCustomerBalances(username, customerPoints, customerCreditCents);
            db.commit();
        } catch (...) {
            db.rollback();
            throw;
        }
    }

    void savePickedUpOrder(int orderNumber, std::time_t time) {
        run("UPDATE orders SET status = 'Picked Up', pickup_date = ? WHERE order_id = ?",
            {formatTime(time), orderNumber});
    }

    void saveMenuItemPrice(int menuItemId, int priceCents) {
        run("UPDATE menu_items SET price = ? WHERE menu_item_id = ?",
            {toDollars(priceCents), menuItemId});
    }

    void saveCustomerContact(const std::string& username, const std::string& email,
                             const std::string& homeAddress) {
        run("UPDATE customers SET email = ?, home_address = ? WHERE username = ?",
            {QString::fromStdString(email), QString::fromStdString(homeAddress),
             QString::fromStdString(username)});
    }

private:
    void saveCustomerBalances(const std::string& username, int points, int creditCents) {
        run("UPDATE customers SET loyalty_points_balance = ?, account_credit = ? WHERE username = ?",
            {points, toDollars(creditCents), QString::fromStdString(username)});
    }
};

#endif
