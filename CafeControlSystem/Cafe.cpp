#include "Cafe.h"
#include <cstddef>
#include "Exceptions.h"
#include "Logger.h"
#include "Utils.h"

Cafe::Cafe(bool withDemoData) {
    if (withDemoData) loadDemoData();
}

void Cafe::loadDemoData() {
    staff_.loadDemoStaff();
    customers_.loadDemoCustomers();
    for (int i = 1; i <= 8; ++i) tables_.add(Table("Стол " + std::to_string(i)));
    menu_.loadDemoMenu();
}

Table& Cafe::getTable(const std::string& name) {
    Table* table = tables_.findIf([&name](const Table& t) { return t.name() == name; });
    if (table == nullptr) throw NotFoundError("Стол «" + name + "» не найден");
    return *table;
}

void Cafe::resetDraft(const std::string& tableName) {
    const Employee* active = staff_.activePhone().empty() ? nullptr : &staff_.get(staff_.activePhone());
    orders_.resetDraft(tableName, active);
}

void Cafe::selectEmployee(const std::string& phone, const std::string& password) {
    const Employee& employee = staff_.select(phone, password);
    orders_.syncEmployee(employee);
}

void Cafe::editEmployee(const std::string& phone, const std::string& surname, const std::string& name) {
    Employee& employee = staff_.edit(phone, surname, name);
    if (orders_.current().employeePhone() == phone) orders_.syncEmployee(employee);
}

void Cafe::removeEmployee(const std::string& phone) {
    staff_.remove(phone, orders_.hasOrdersForEmployee(phone));
}

void Cafe::editCustomer(const std::string& oldPhone, const std::string& surname,
    const std::string& name, const std::string& newPhone) {
    Customer& customer = customers_.edit(oldPhone, surname, name, newPhone);
    orders_.syncCustomerIfMatches(oldPhone, customer);
}

void Cafe::removeCustomer(const std::string& phone) {
    customers_.remove(phone);
    orders_.clearCustomerIfMatches(phone);
}

void Cafe::editDish(const std::string& oldName, const Dish& updatedTemplate) {
    if (menu_.editDish(staff_.isAdmin(), oldName, updatedTemplate)) {
        orders_.renameDishInOpenOrders(oldName, menu_.getDish(updatedTemplate.name()).name());
    }
}

void Cafe::addTable(const std::string& name) {
    staff_.requireAdmin();
    Table table(name);
    if (tables_.findIf([&table](const Table& t) { return t == table; }))
        throw DuplicateError("Стол «" + table.name() + "» уже есть");
    tables_.add(table);
    Logger::write("Добавлен стол «" + table.name() + "»");
}

void Cafe::renameTable(const std::string& oldName, const std::string& newName) {
    staff_.requireAdmin();
    Table& table = getTable(oldName);
    Table renamed(newName);
    if (renamed.name() != oldName && tables_.findIf([&renamed](const Table& t) { return t == renamed; }))
        throw DuplicateError("Стол «" + renamed.name() + "» уже есть");
    table.rename(newName);
    if (table.status() == TableStatus::Unpaid)
        orders_.renameTableInOpenOrder(table.orderNumber(), table.name());
    Logger::write("Стол «" + oldName + "» переименован в «" + table.name() + "»");
}

void Cafe::removeTable(const std::string& name) {
    staff_.requireAdmin();
    Table& table = getTable(name);
    if (!table.isFree())
        throw RuleViolationError("Стол «" + name + "» сейчас " + table.statusText() + ", удалять его нельзя");
    int index = tables_.indexIf([&table](const Table& t) { return t == table; });
    if (index < 0) throw NotFoundError("Стол не найден");
    tables_.removeAt(static_cast<std::size_t>(index));
    Logger::write("Удалён стол «" + name + "»");
}

void Cafe::startOrder(const std::string& tableName) {
    if (staff_.activePhone().empty()) throw RuleViolationError("Сначала выберите сотрудника");
    if (orders_.hasDraft()) throw RuleViolationError("Оформление заказа уже открыто");
    if (!tableName.empty()) {
        Table& table = getTable(tableName);
        if (!table.isFree())
            throw RuleViolationError("Стол «" + tableName + "» сейчас " + table.statusText());
    }
    orders_.beginDraft(tableName, staff_.get(staff_.activePhone()));
}

void Cafe::editOrder(const std::string& tableName) {
    if (staff_.activePhone().empty()) throw RuleViolationError("Сначала выберите сотрудника");
    if (orders_.hasDraft()) throw RuleViolationError("Оформление заказа уже открыто");
    Table& table = getTable(tableName);
    if (table.status() != TableStatus::Unpaid)
        throw RuleViolationError("Править можно только неоплаченный заказ. Стол «" + tableName +
            "» сейчас " + table.statusText());
    orders_.beginEdit(table.orderNumber(), tableName);
}

void Cafe::cancelOrder() {
    const Employee* active = staff_.activePhone().empty() ? nullptr : &staff_.get(staff_.activePhone());
    orders_.cancelOrder(menu_, active);
}

void Cafe::sendPrecheck() {
    orders_.requireDraft();
    const Order& draft = orders_.current();
    if (draft.tableName().empty())
        throw RuleViolationError("Пречек оформляется только для заказа на стол");
    draft.canPay();
    Table& table = getTable(draft.tableName());
    if (orders_.isEditingOrder() &&
        (table.status() != TableStatus::Unpaid || table.orderNumber() != draft.number())) {
        throw RuleViolationError("Стол «" + table.name() + "» больше не связан с этим заказом");
    }

    bool isExisting = false;
    Order& stored = orders_.preparePrecheck(isExisting);
    if (isExisting) {
        stored = draft;
        Logger::write("Изменён заказ №" + std::to_string(stored.number()) + ", " + table.name());
    }
    else {
        table.take(stored.number(), false);
        Logger::write("Пречек: заказ №" + std::to_string(stored.number()) + ", " + table.name());
    }
    const Employee* active = staff_.activePhone().empty() ? nullptr : &staff_.get(staff_.activePhone());
    orders_.finishDraft(active);
}

void Cafe::registerPayment(const Order& paidOrder) {
    Employee& employee = staff_.get(paidOrder.employeePhone());
    employee.addReceipt(paidOrder.number(), paidOrder.total());
    if (!paidOrder.customerPhone().empty()) {
        Customer* customer = customers_.findPtr(paidOrder.customerPhone());
        if (customer != nullptr) customer->addPurchase(paidOrder.total());
    }
    orders_.archivePaid(paidOrder);
    Logger::write("Оплачен заказ №" + std::to_string(paidOrder.number()) + " на сумму " +
        formatMoney(paidOrder.total()));
}

int Cafe::payCurrentOrder() {
    orders_.requireDraft();
    const Order& draft = orders_.current();
    draft.canPay();
    staff_.get(draft.employeePhone());
    bool editing = orders_.isEditingOrder();
    Table* table = nullptr;
    if (!draft.tableName().empty()) {
        table = &getTable(draft.tableName());
        if (editing) {
            if (table->status() != TableStatus::Unpaid || table->orderNumber() != draft.number())
                throw RuleViolationError("Стол «" + table->name() + "» больше не связан с этим заказом");
        }
        else if (!table->isFree()) {
            throw RuleViolationError("Стол «" + table->name() + "» сейчас " + table->statusText());
        }
    }

    int number = 0;
    Order paid = orders_.takePaidCurrent(editing, number);
    if (table != nullptr) {
        if (editing) table->pay();
        else table->take(number, true);
    }
    registerPayment(paid);
    resetDraft("");
    return number;
}

void Cafe::payTable(const std::string& tableName) {
    if (orders_.hasDraft()) throw RuleViolationError("Сначала закройте оформление заказа");
    Table& table = getTable(tableName);
    if (table.status() != TableStatus::Unpaid)
        throw RuleViolationError("За столом «" + tableName + "» нет неоплаченного счёта");
    Order order = orders_.takeOpenOrder(table.orderNumber(), tableName);
    registerPayment(order);
    table.pay();
}

void Cafe::releaseTable(const std::string& tableName) {
    if (orders_.hasDraft()) throw RuleViolationError("Сначала закройте оформление заказа");
    getTable(tableName).release();
    Logger::write("Освобождён стол «" + tableName + "»");
}

void Cafe::moveTable(const std::string& from, const std::string& to) {
    if (orders_.hasDraft()) throw RuleViolationError("Сначала закройте оформление заказа");
    if (from == to) throw ValidationError("Выберите другой стол");
    Table& source = getTable(from);
    Table& target = getTable(to);
    if (source.isFree()) throw RuleViolationError("Стол «" + from + "» свободен, переносить нечего");
    if (!target.isFree())
        throw RuleViolationError("Стол «" + to + "» не свободен (" + target.statusText() + ")");
    if (source.status() == TableStatus::Unpaid)
        orders_.renameTableInOpenOrder(source.orderNumber(), to);
    target.restore(source.status(), source.orderNumber());
    source.restore(TableStatus::Free, 0);
    Logger::write("Перенос: «" + from + "» -> «" + to + "»");
}