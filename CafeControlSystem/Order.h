#pragma once
#include <ostream>
#include <string>
#include <utility>
#include <vector>
#include "Menu.h"
#include "Person.h"

class OrderLine {
public:
    OrderLine(const std::string& dishName, double price, int quantity,
        const std::string& comboName = "")
        : dishName_(dishName), price_(price), quantity_(quantity), comboName_(comboName) {}

    const std::string& dishName() const { return dishName_; }
    double price() const { return price_; }
    int quantity() const { return quantity_; }
    const std::string& comboName() const { return comboName_; }
    bool isFromCombo() const { return !comboName_.empty(); }
    double sum() const { return price_ * quantity_; }
    void addQuantity(int delta) { quantity_ += delta; }
    void setDishName(const std::string& dishName) { dishName_ = dishName; }

private:
    std::string dishName_;
    double price_;
    int quantity_;
    std::string comboName_;
};

struct OrderSnapshot {
    bool paid = false;
    std::string tableName;
    std::string employeeName;
    std::string employeePhone;
    std::string customerName;
    std::string customerPhone;
    int discountPercent = 0;
    std::string comment;
    std::string dateTime;
    std::vector<OrderLine> lines;
};

class Order {
public:
    explicit Order(int number = 0);

    int number() const { return number_; }
    bool isPaid() const { return isPaid_; }
    const std::string& tableName() const { return tableName_; }
    const std::string& employeeName() const { return employeeName_; }
    const std::string& employeePhone() const { return employeePhone_; }
    const std::string& customerName() const { return customerName_; }
    const std::string& customerPhone() const { return customerPhone_; }
    const std::string& comment() const { return comment_; }
    const std::string& dateTime() const { return dateTime_; }
    int discountPercent() const { return discountPercent_; }
    const std::vector<OrderLine>& lines() const { return lines_; }

    double subtotal() const;
    double discountAmount() const;
    double total() const;
    int comboQuantity(const std::string& comboName) const;

    void setTable(const std::string& tableName) { tableName_ = tableName; }
    void setEmployee(const Employee& employee);
    void setCustomer(const Customer& customer);
    void clearCustomer();
    void setComment(const std::string& comment);

    void addDish(Dish& dish, int qty);
    void removeDish(Dish& dish, int qty);
    void removeLine(const std::string& dishName, int qty);
    void addCombo(const std::string& comboName, const std::vector<Dish*>& dishes,
        int discountPercent, int qty);
    std::vector<std::pair<std::string, int>> removeCombo(const std::string& comboName, int qty);

    void renameDish(const std::string& oldName, const std::string& newName);
    void stampTime();

    void canPay() const;
    void pay();
    void restore(const OrderSnapshot& data);

    Order& operator+=(Dish& dish);
    Order& operator-=(Dish& dish);

    friend bool operator==(const Order& a, const Order& b) { return a.number_ == b.number_; }
    friend bool operator<(const Order& a, const Order& b) { return a.total() < b.total(); }

    friend std::string toText(const Order& order);
    friend std::ostream& operator<<(std::ostream& out, const Order& order) {
        return out << toText(order);
    }

private:
    void checkEditable() const;

    int number_;
    bool isPaid_ = false;
    std::string tableName_;
    std::string employeeName_;
    std::string employeePhone_;
    std::string customerName_;
    std::string customerPhone_;
    int discountPercent_ = 0;
    std::string comment_;
    std::string dateTime_;
    std::vector<OrderLine> lines_;
};

std::string toText(const Order& order);