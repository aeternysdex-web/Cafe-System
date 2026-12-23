#include "OrderManager.h"
#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include "Exceptions.h"

void OrderManager::requireDraft() const {
    if (!draftActive_) throw RuleViolationError("Оформление заказа не открыто");
}

const Order* OrderManager::editedOrder() const {
    if (!draftActive_) return nullptr;
    return openOrders_.findIf([this](const Order& o) { return o.number() == current_.number(); });
}

bool OrderManager::draftChanged() const {
    const Order* original = editedOrder();
    if (original == nullptr) return !current_.lines().empty();
    if (original->lines().size() != current_.lines().size() ||
        original->customerPhone() != current_.customerPhone() ||
        original->comment() != current_.comment())
        return true;
    for (std::size_t i = 0; i < original->lines().size(); ++i) {
        if (original->lines()[i].dishName() != current_.lines()[i].dishName() ||
            original->lines()[i].comboName() != current_.lines()[i].comboName() ||
            original->lines()[i].quantity() != current_.lines()[i].quantity())
            return true;
    }
    return false;
}

void OrderManager::setCustomer(const Customer& customer) {
    current_.setCustomer(customer);
}

void OrderManager::clearCustomer() {
    current_.clearCustomer();
}

void OrderManager::setComment(const std::string& comment) {
    current_.setComment(comment);
}

void OrderManager::addToOrder(MenuCatalog& menu, const std::string& dishName, int qty) {
    requireDraft();
    current_.addDish(menu.getDish(dishName), qty);
}

void OrderManager::removeFromOrder(MenuCatalog& menu, const std::string& dishName, int qty) {
    requireDraft();
    Dish* dish = menu.findDishPtr(dishName);
    if (dish != nullptr) current_.removeDish(*dish, qty);
    else current_.removeLine(dishName, qty);
}

void OrderManager::addComboToOrder(MenuCatalog& menu, const std::string& comboName, int qty) {
    requireDraft();
    const Combo& combo = menu.getCombo(comboName);
    std::vector<Dish*> dishes;
    dishes.reserve(combo.dishNames().size());
    for (const std::string& dishName : combo.dishNames()) {
        dishes.push_back(&menu.getDish(dishName));
    }
    current_.addCombo(combo.name(), dishes, combo.discountPercent(), qty);
}

void OrderManager::removeComboFromOrder(MenuCatalog& menu, const std::string& comboName, int qty) {
    requireDraft();
    auto removed = current_.removeCombo(comboName, qty);
    for (const auto& item : removed) {
        Dish* dish = menu.findDishPtr(item.first);
        if (dish != nullptr) dish->giveBack(item.second);
    }
}

void OrderManager::clearCurrentOrder(MenuCatalog& menu) {
    requireDraft();
    std::vector<OrderLine> lines = current_.lines();
    for (const auto& line : lines) {
        if (line.isFromCombo()) {
            int comboQty = current_.comboQuantity(line.comboName());
            if (comboQty > 0) removeComboFromOrder(menu, line.comboName(), comboQty);
        }
        else {
            removeFromOrder(menu, line.dishName(), line.quantity());
        }
    }
    current_.clearCustomer();
    current_.setComment("");
}

void OrderManager::resetDraft(const std::string& tableName, const Employee* activeEmployee) {
    current_ = Order(nextNumber_);
    if (activeEmployee != nullptr) current_.setEmployee(*activeEmployee);
    current_.setTable(tableName);
}

void OrderManager::beginDraft(const std::string& tableName, const Employee& employee) {
    resetDraft(tableName, &employee);
    draftActive_ = true;
}

void OrderManager::beginEdit(int orderNumber, const std::string& tableName) {
    const Order* open = openOrders_.findIf([orderNumber](const Order& o) { return o.number() == orderNumber; });
    if (open == nullptr) throw NotFoundError("Открытый заказ стола «" + tableName + "» не найден");
    current_ = *open;
    draftActive_ = true;
}

void OrderManager::cancelOrder(MenuCatalog& menu, const Employee* activeEmployee) {
    requireDraft();
    std::map<std::string, int, std::less<>> toReturn;
    for (const auto& line : current_.lines()) toReturn[line.dishName()] += line.quantity();
    const Order* original = editedOrder();
    if (original != nullptr)
        for (const auto& line : original->lines()) toReturn[line.dishName()] -= line.quantity();
    for (const auto& [dishName, delta] : toReturn) {
        Dish* dish = menu.findDishPtr(dishName);
        if (dish == nullptr || dish->isMadeToOrder()) continue;
        if (delta > 0) dish->giveBack(delta);
        if (delta < 0) dish->setPortions(std::max(0, dish->portions() + delta));
    }
    draftActive_ = false;
    resetDraft("", activeEmployee);
}

void OrderManager::finishDraft(const Employee* activeEmployee) {
    draftActive_ = false;
    resetDraft("", activeEmployee);
}

Order& OrderManager::preparePrecheck(bool& isExisting) {
    requireDraft();
    current_.canPay();
    Order* stored = openOrders_.findIf([this](const Order& o) { return o.number() == current_.number(); });
    if (stored != nullptr) {
        isExisting = true;
        return *stored;
    }
    isExisting = false;
    current_.stampTime();
    openOrders_.add(current_);
    ++nextNumber_;
    return openOrders_.all().back();
}

Order OrderManager::takePaidCurrent(bool editing, int& outNumber) {
    current_.pay();
    outNumber = current_.number();
    Order paid = current_;
    if (editing) {
        int index = openOrders_.indexIf([outNumber](const Order& o) { return o.number() == outNumber; });
        if (index >= 0) openOrders_.removeAt(static_cast<std::size_t>(index));
    }
    else {
        ++nextNumber_;
    }
    draftActive_ = false;
    return paid;
}

Order OrderManager::takeOpenOrder(int orderNumber, const std::string& tableName) {
    int index = openOrders_.indexIf([orderNumber](const Order& o) { return o.number() == orderNumber; });
    if (index < 0) throw NotFoundError("Открытый заказ стола «" + tableName + "» не найден");
    Order order = openOrders_.at(static_cast<std::size_t>(index));
    order.pay();
    openOrders_.removeAt(static_cast<std::size_t>(index));
    return order;
}

void OrderManager::archivePaid(const Order& paidOrder) {
    history_.add(paidOrder);
}

void OrderManager::syncEmployee(const Employee& employee) {
    current_.setEmployee(employee);
}

void OrderManager::syncCustomerIfMatches(const std::string& oldPhone, const Customer& customer) {
    if (current_.customerPhone() == oldPhone) current_.setCustomer(customer);
}

void OrderManager::clearCustomerIfMatches(const std::string& phone) {
    if (current_.customerPhone() == phone) current_.clearCustomer();
}

void OrderManager::renameDishInOpenOrders(const std::string& oldName, const std::string& newName) {
    for (auto& order : openOrders_.all()) {
        order.renameDish(oldName, newName);
    }
}

void OrderManager::renameTableInOpenOrder(int orderNumber, const std::string& newTableName) {
    Order* open = openOrders_.findIf([orderNumber](const Order& o) { return o.number() == orderNumber; });
    if (open != nullptr) open->setTable(newTableName);
}

bool OrderManager::hasOrdersForEmployee(const std::string& phone) const {
    return history_.findIf([&phone](const Order& o) { return o.employeePhone() == phone; }) != nullptr ||
        openOrders_.findIf([&phone](const Order& o) { return o.employeePhone() == phone; }) != nullptr;
}