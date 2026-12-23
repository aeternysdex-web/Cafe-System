#include "PeopleDirectory.h"
#include <algorithm>
#include <cstddef>
#include "Exceptions.h"
#include "Logger.h"
#include "Utils.h"

void StaffDirectory::requireAdmin() const {
    if (!adminMode_) {
        throw AccessDeniedError("Это действие доступно только администратору. "
            "Выберите администратора в списке сотрудников и введите пароль");
    }
}

Employee& StaffDirectory::get(const std::string& phone) {
    const EmployeePtr* slot = staff_.findIf([&phone](const EmployeePtr& e) { return e->phone() == phone; });
    if (slot == nullptr) throw NotFoundError("Сотрудник с телефоном " + phone + " не найден");
    return **slot;
}

const Employee& StaffDirectory::get(const std::string& phone) const {
    const EmployeePtr* slot = staff_.findIf([&phone](const EmployeePtr& e) { return e->phone() == phone; });
    if (slot == nullptr) throw NotFoundError("Сотрудник с телефоном " + phone + " не найден");
    return **slot;
}

const Employee& StaffDirectory::select(const std::string& phone, const std::string& password) {
    const Employee& employee = get(phone);
    if (employee.isAdmin()) {
        const auto* admin = dynamic_cast<const Administrator*>(&employee);
        if (admin == nullptr || !admin->checkPassword(password)) {
            Logger::write("Неудачная попытка входа администратора " + employee.fullName());
            throw AccessDeniedError("Неверный пароль администратора");
        }
    }
    adminMode_ = employee.isAdmin();
    activePhone_ = phone;
    Logger::write("За кассой: " + employee.fullName() + (adminMode_ ? " (администратор)" : ""));
    return employee;
}

void StaffDirectory::add(const std::string& surname, const std::string& name, const std::string& phone) {
    requireAdmin();
    auto newcomer = std::make_shared<Employee>(surname, name, phone);
    if (staff_.findIf([&newcomer](const EmployeePtr& e) { return *e == *newcomer; }))
        throw DuplicateError("Сотрудник с таким телефоном уже есть");
    staff_.add(newcomer);
    Logger::write("Добавлен сотрудник " + newcomer->fullName());
}

Employee& StaffDirectory::edit(const std::string& phone, const std::string& surname, const std::string& name) {
    requireAdmin();
    Employee& employee = get(phone);
    employee.setName(surname, name);
    Logger::write("Изменён сотрудник " + employee.fullName());
    return employee;
}

void StaffDirectory::remove(const std::string& phone, bool hasOrders) {
    requireAdmin();
    const Employee& employee = get(phone);
    if (employee.isAdmin())
        throw RuleViolationError("Администратора удалить нельзя");
    if (hasOrders)
        throw RuleViolationError("У сотрудника " + employee.fullName() +
            " есть заказы (открытые или оплаченные), удалять его нельзя");
    int index = staff_.indexIf([&phone](const EmployeePtr& e) { return e->phone() == phone; });
    if (index < 0) throw NotFoundError("Сотрудник не найден");
    std::string fullName = employee.fullName();
    staff_.removeAt(static_cast<std::size_t>(index));
    Logger::write("Удалён сотрудник " + fullName);
}

void StaffDirectory::loadDemoStaff() {
    staff_.add(std::make_shared<Administrator>("Кузнецов", "Павел", "+375290000000", "admin123"));
    staff_.add(std::make_shared<Employee>("Петров", "Иван", "+375291111111"));
    staff_.add(std::make_shared<Employee>("Сидорова", "Анна", "+375292222222"));
    staff_.add(std::make_shared<Employee>("Войнах", "Даша", "+375445107959"));
}

const Customer& CustomerDirectory::findByPhonePart(const std::string& query) const {
    std::string clean = trim(query);
    if (clean.empty()) throw ValidationError("Введите телефон клиента");
    auto matches = [&clean](const Customer& c) {
        return std::search(c.phone().begin(), c.phone().end(),
            clean.begin(), clean.end()) != c.phone().end();
        };
    int matchesCount = countIf(customers_.all(), matches);
    if (matchesCount == 0) throw NotFoundError("Клиент с таким телефоном не найден");
    if (matchesCount > 1) throw ValidationError("Найдено несколько клиентов, введите номер полностью");
    return *customers_.findIf(matches);
}

Customer* CustomerDirectory::findPtr(const std::string& phone) {
    return customers_.findIf([&phone](const Customer& c) { return c.phone() == phone; });
}

Customer& CustomerDirectory::get(const std::string& phone) {
    Customer* customer = findPtr(phone);
    if (customer == nullptr) throw NotFoundError("Клиент с телефоном " + phone + " не найден");
    return *customer;
}

void CustomerDirectory::add(const std::string& surname, const std::string& name, const std::string& phone) {
    Customer newcomer(surname, name, phone);
    if (customers_.findIf([&newcomer](const Customer& c) { return c == newcomer; }))
        throw DuplicateError("Клиент с таким телефоном уже есть");
    customers_.add(newcomer);
    Logger::write("Добавлен клиент " + newcomer.fullName());
}

Customer& CustomerDirectory::edit(const std::string& oldPhone, const std::string& surname,
    const std::string& name, const std::string& newPhone) {
    Customer& customer = get(oldPhone);
    Customer updated(surname, name, newPhone, customer.totalSpent());
    if (updated.phone() != oldPhone &&
        customers_.findIf([&updated](const Customer& c) { return c == updated; }))
        throw DuplicateError("Клиент с таким телефоном уже есть");
    customer = updated;
    Logger::write("Изменён клиент " + customer.fullName());
    return customer;
}

void CustomerDirectory::remove(const std::string& phone) {
    int index = customers_.indexIf([&phone](const Customer& c) { return c.phone() == phone; });
    if (index < 0) throw NotFoundError("Клиент с телефоном " + phone + " не найден");
    std::string fullName = customers_.at(static_cast<std::size_t>(index)).fullName();
    customers_.removeAt(static_cast<std::size_t>(index));
    Logger::write("Удалён клиент " + fullName);
}

void CustomerDirectory::loadDemoCustomers() {
    customers_.add(Customer("Ким", "Мария", "+375293333333", 480.0));
    customers_.add(Customer("Новик", "Олег", "+375294444444", 0.0));
    customers_.add(Customer("Голякевич", "Катя", "+375333638022", 1100.0));
}