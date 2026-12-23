#include "Order.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <set>
#include "Exceptions.h"
#include "Utils.h"

namespace {

    void appendComboText(std::string& text, int& lineNum, const std::vector<OrderLine>& lines,
        std::size_t startIndex, const Order& order) {
        const std::string& combo = lines[startIndex].comboName();
        double comboSum = 0.0;
        std::vector<std::string> components;
        for (std::size_t j = startIndex; j < lines.size(); ++j) {
            if (lines[j].comboName() != combo) continue;
            comboSum += lines[j].sum();
            if (std::find(components.begin(), components.end(), lines[j].dishName()) == components.end()) {
                components.push_back(lines[j].dishName());
            }
        }
        int comboQty = order.comboQuantity(combo);
        double unitPrice = comboQty > 0 ? (comboSum / comboQty) : 0.0;
        std::string compText;
        for (std::size_t c = 0; c < components.size(); ++c) {
            if (c > 0) compText += ", ";
            compText += components[c];
        }
        text += "  " + std::to_string(lineNum++) + ". Комбо «" + combo + "»\n" +
            "       Состав: " + compText + "\n" +
            "       " + std::to_string(comboQty) + " x " + formatMoney(unitPrice) +
            " = " + formatMoney(comboSum) + "\n";
    }

}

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

int Order::comboQuantity(const std::string& comboName) const {
    if (comboName.empty()) return 0;
    std::map<std::string, int, std::less<>> perDish;
    for (const auto& line : lines_) {
        if (line.comboName() == comboName) perDish[line.dishName()] += line.quantity();
    }
    if (perDish.empty()) return 0;
    int minQty = perDish.begin()->second;
    for (const auto& entry : perDish) {
        minQty = std::min(minQty, entry.second);
    }
    return minQty;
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
        if (line.dishName() == dish.name() && !line.isFromCombo()) {
            line.addQuantity(qty);
            return;
        }
    }
    lines_.emplace_back(dish.name(), dish.price(), qty);
}

void Order::removeDish(Dish& dish, int qty) {
    checkEditable();
    if (qty <= 0)
        throw ValidationError("Количество должно быть больше нуля");
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (lines_[i].dishName() != dish.name() || lines_[i].isFromCombo()) continue;
        if (qty > lines_[i].quantity())
            throw RuleViolationError("В заказе только " + std::to_string(lines_[i].quantity()) + " порц.");
        lines_[i].addQuantity(-qty);
        if (lines_[i].quantity() == 0)
            lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(i));
        dish.giveBack(qty);
        return;
    }
    throw NotFoundError("Обычной позиции блюда «" + dish.name() + "» нет в заказе");
}

void Order::removeLine(const std::string& dishName, int qty) {
    checkEditable();
    if (qty <= 0)
        throw ValidationError("Количество должно быть больше нуля");
    for (std::size_t i = 0; i < lines_.size(); ++i) {
        if (lines_[i].dishName() != dishName || lines_[i].isFromCombo()) continue;
        if (qty > lines_[i].quantity())
            throw RuleViolationError("В заказе только " + std::to_string(lines_[i].quantity()) + " порц.");
        lines_[i].addQuantity(-qty);
        if (lines_[i].quantity() == 0)
            lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(i));
        return;
    }
    throw NotFoundError("Блюда «" + dishName + "» нет в заказе");
}

void Order::addCombo(const std::string& comboName, const std::vector<Dish*>& dishes,
    int discountPercent, int qty) {
    checkEditable();
    if (qty <= 0)
        throw ValidationError("Количество должно быть больше нуля");
    if (comboName.empty())
        throw ValidationError("Название комбо не может быть пустым");
    if (dishes.size() < 2)
        throw ValidationError("Комбо должно содержать не менее двух блюд");

    std::map<Dish*, int> needed;
    for (Dish* dish : dishes) {
        if (dish == nullptr) throw NotFoundError("Одно из блюд комбо не найдено в меню");
        needed[dish] += qty;
    }
    for (const auto& item : needed)
        item.first->check(item.second);
    for (const auto& item : needed)
        item.first->take(item.second);

    double rawSum = 0.0;
    for (const Dish* dish : dishes) rawSum += dish->price();
    double targetTotal = std::round(rawSum * (100 - discountPercent)) / 100.0;
    double assigned = 0.0;

    for (std::size_t i = 0; i < dishes.size(); ++i) {
        const Dish& dish = *dishes[i];
        double unitPrice = 0.0;
        if (i + 1 == dishes.size()) {
            unitPrice = std::max(0.0, std::round((targetTotal - assigned) * 100.0) / 100.0);
        }
        else {
            unitPrice = std::round(dish.price() * (100 - discountPercent)) / 100.0;
            assigned += unitPrice;
        }

        bool merged = false;
        for (auto& line : lines_) {
            if (line.dishName() == dish.name() && line.comboName() == comboName &&
                std::abs(line.price() - unitPrice) < 0.005) {
                line.addQuantity(qty);
                merged = true;
                break;
            }
        }
        if (!merged) {
            lines_.emplace_back(dish.name(), unitPrice, qty, comboName);
        }
    }
}

std::vector<std::pair<std::string, int>> Order::removeCombo(const std::string& comboName, int qty) {
    checkEditable();
    if (qty <= 0)
        throw ValidationError("Количество должно быть больше нуля");
    int available = comboQuantity(comboName);
    if (available == 0)
        throw NotFoundError("Комбо «" + comboName + "» нет в заказе");
    if (qty > available)
        throw RuleViolationError("В заказе только " + std::to_string(available) + " наб. комбо");

    std::map<std::string, int, std::less<>> remainingToRemove;
    for (const auto& line : lines_) {
        if (line.comboName() == comboName) remainingToRemove[line.dishName()] = qty;
    }

    for (std::size_t i = lines_.size(); i > 0; --i) {
        std::size_t idx = i - 1;
        if (lines_[idx].comboName() != comboName) continue;
        auto it = remainingToRemove.find(lines_[idx].dishName());
        if (it == remainingToRemove.end() || it->second <= 0) continue;

        int takeOff = std::min(lines_[idx].quantity(), it->second);
        lines_[idx].addQuantity(-takeOff);
        it->second -= takeOff;
        if (lines_[idx].quantity() == 0)
            lines_.erase(lines_.begin() + static_cast<std::ptrdiff_t>(idx));
    }

    std::vector<std::pair<std::string, int>> removed;
    for (const auto& entry : remainingToRemove) {
        removed.emplace_back(entry.first, qty);
    }
    return removed;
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
    int n = 1;
    std::set<std::string, std::less<>> printedCombos;
    for (std::size_t i = 0; i < order.lines_.size(); ++i) {
        const auto& line = order.lines_[i];
        if (!line.isFromCombo()) {
            text += "  " + std::to_string(n++) + ". " + line.dishName() + "\n" +
                "       " + std::to_string(line.quantity()) + " x " + formatMoney(line.price()) +
                " = " + formatMoney(line.sum()) + "\n";
            continue;
        }
        if (printedCombos.count(line.comboName()) == 0) {
            printedCombos.insert(line.comboName());
            appendComboText(text, n, order.lines_, i, order);
        }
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