#include "Order.h"
#include <cstddef>
#include "Exceptions.h"
#include "Utils.h"

Order::Order(int number)
    : number_(number), isPaid_(false), discountPercent_(0) {}

double Order::subtotal() const {
    double sum = 0;
    for (const auto& line : lines_) sum += line.sum();
    return sum;
}

double Order::discountAmount() const {
    return subtotal() * discountPercent_ / 100.0;
}

double Order::total() const {
    return subtotal() - discountAmount();
}

void Order::checkEditable() const {
    if (isPaid_)
        throw RuleViolationError("Заказ уже оплачен, его нельзя изменить");
}

void Order::setEmployee(const Employee& employee) {
    checkEditable();
    employeeName_ = employee.fullName();
    employeePhone_ = employee.phone();
}

void Order::setCustomer(const Customer& customer) {
    checkEditable();
    customerName_ = customer.fullName();
    customerPhone_ = customer.phone();
    discountPercent_ = customer.discountPercent();
}

void Order::clearCustomer() {
    checkEditable();
    customerName_.clear();
    customerPhone_.clear();
    discountPercent_ = 0;
}

void Order::setComment(const std::string& comment) {
    checkEditable();
    std::string clean;
    for (char c : comment) {
        if (c == '|' || c == ';') clean += '/';
        else if (c == '\n' || c == '\r') clean += ' ';
        else clean += c;
    }
    comment_ = trim(clean);
}

void Order::addDish(Dish& dish, int qty) {
    checkEditable();
    dish.take(qty);

    for (auto& line : lines_) {
        if (line.dishName() == dish.name()) {
            line.addQuantity(qty);
            return;
        }
    }
    lines_.push_back(OrderLine(dish.name(), dish.price(), qty));
}

void Order::removeDish(Dish& dish, int qty) {
    checkEditable();
    if (qty <= 0)
        throw ValidationError("Количество должно быть больше нуля");
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (lines_[i].dishName() != dish.name()) continue;
        if (qty > lines_[i].quantity())
            throw RuleViolationError("В заказе только " + std::to_string(lines_[i].quantity()) + " порц.");
        lines_[i].addQuantity(-qty);
        if (lines_[i].quantity() == 0)
            lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(i));
        dish.giveBack(qty);
        return;
    }
    throw NotFoundError("Блюда «" + dish.name() + "» нет в заказе");
}

void Order::removeLine(const std::string& dishName, int qty) {
    checkEditable();
    if (qty <= 0)
        throw ValidationError("Количество должно быть больше нуля");
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (lines_[i].dishName() != dishName) continue;
        if (qty > lines_[i].quantity())
            throw RuleViolationError("В заказе только " + std::to_string(lines_[i].quantity()) + " порц.");
        lines_[i].addQuantity(-qty);
        if (lines_[i].quantity() == 0)
            lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(i));
        return;
    }
    throw NotFoundError("Блюда «" + dishName + "» нет в заказе");
}

void Order::renameDish(const std::string& oldName, const std::string& newName) {
    checkEditable();
    for (auto& line : lines_) {
        if (line.dishName() == oldName) line.setDishName(newName);
    }
}

void Order::stampTime() {
    if (dateTime_.empty()) dateTime_ = nowString();
}

void Order::canPay() const {
    if (isPaid_)
        throw RuleViolationError("Заказ уже оплачен");
    if (lines_.empty())
        throw RuleViolationError("Нельзя оформить пустой заказ");
    if (employeePhone_.empty())
        throw RuleViolationError("Не выбран сотрудник");
}

void Order::pay() {
    canPay();
    isPaid_ = true;
    dateTime_ = nowString();
}

void Order::restore(bool paid, const std::string& tableName,
    const std::string& employeeName, const std::string& employeePhone,
    const std::string& customerName, const std::string& customerPhone,
    int discountPercent, const std::string& comment,
    const std::string& dateTime, const std::vector<OrderLine>& lines) {
    if (lines.empty()) throw ValidationError("В заказе №" + std::to_string(number_) + " нет блюд");
    if (employeePhone.empty()) throw ValidationError("В заказе №" + std::to_string(number_) + " не указан сотрудник");
    if (discountPercent < 0 || discountPercent > 100)
        throw ValidationError("Скидка должна быть от 0 до 100%");
    tableName_ = tableName;
    employeeName_ = employeeName;
    employeePhone_ = employeePhone;
    customerName_ = customerName;
    customerPhone_ = customerPhone;
    discountPercent_ = discountPercent;
    comment_ = comment;
    dateTime_ = dateTime;
    lines_ = lines;
    isPaid_ = paid;
}

Order& Order::operator+=(Dish& dish) {
    addDish(dish, 1);
    return *this;
}

Order& Order::operator-=(Dish& dish) {
    removeDish(dish, 1);
    return *this;
}

std::string toText(const Order& order) {
    std::string text;
    text += "Заказ №" + std::to_string(order.number_);
    text += order.isPaid_ ? " (оплачен)\n" : " (пречек, не оплачен)\n";
    if (!order.dateTime_.empty()) text += "Дата: " + order.dateTime_ + "\n";
    text += order.tableName_.empty() ? std::string("Быстрый заказ\n") : "Стол: " + order.tableName_ + "\n";
    text += "Сотрудник: " + (order.employeeName_.empty() ? std::string("-") : order.employeeName_) + "\n";
    text += "Клиент: " + (order.customerName_.empty() ? std::string("-") : order.customerName_) + "\n";
    text += "Блюда:\n";
    for (std::size_t i = 0; i < order.lines_.size(); ++i) {
        const auto& line = order.lines_[i];
        text += "  " + std::to_string(i + 1) + ". " + line.dishName() + "\n" +
            "       " + std::to_string(line.quantity()) + " x " + formatMoney(line.price()) +
            " = " + formatMoney(line.sum()) + "\n";
    }
    if (!order.comment_.empty())
        text += "Комментарий: " + order.comment_ + "\n";
    text += "Сумма: " + formatMoney(order.subtotal()) + "\n";
    text += "Скидка (" + std::to_string(order.discountPercent_) + "%): -" +
        formatMoney(order.discountAmount()) + "\n";
    text += "ИТОГО: " + formatMoney(order.total()) + "\n";
    return text;
}

std::ostream& operator<<(std::ostream& out, const Order& order) {
    return out << toText(order);
}