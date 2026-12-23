#include "Person.h"
#include "Exceptions.h"
#include "Utils.h"

static void checkPhone(const std::string& phone) {
    if (phone.size() < 7 || phone.size() > 15) {
        throw ValidationError("Телефон должен содержать от 7 до 15 символов");
    }
    for (std::size_t i = 0; i < phone.size(); ++i) {
        char c = phone[i];
        bool ok = (c >= '0' && c <= '9') || (i == 0 && c == '+');
        if (!ok) {
            throw ValidationError("Телефон может содержать только цифры и «+» в начале");
        }
    }
}

Person::Person(const std::string& surname, const std::string& name, const std::string& phone) {
    checkText(surname, "Фамилия");
    checkText(name, "Имя");
    std::string cleanPhone = trim(phone);
    checkPhone(cleanPhone);
    surname_ = trim(surname);
    name_ = trim(name);
    phone_ = cleanPhone;
}

void Person::setName(const std::string& surname, const std::string& name) {
    checkText(surname, "Фамилия");
    checkText(name, "Имя");
    surname_ = trim(surname);
    name_ = trim(name);
}

Employee::Employee(const std::string& surname, const std::string& name, const std::string& phone)
    : Person(surname, name, phone) {}

std::string Employee::describe() const {
    return fullName() + ", тел. " + phone() +
        ", заказов: " + std::to_string(receipts_.size()) +
        ", выручка: " + formatMoney(revenue_);
}

void Employee::addReceipt(int number, double amount) {
    receipts_.push_back(number);
    revenue_ += amount;
}

Administrator::Administrator(const std::string& surname, const std::string& name,
    const std::string& phone, const std::string& password)
    : Employee(surname, name, phone), password_(password) {
    if (password.empty() || hasBadChars(password)) {
        throw ValidationError("Пароль не может быть пустым и содержать символы | ;");
    }
}

std::string Administrator::describe() const {
    return Employee::describe() + " [есть доступ к редактированию]";
}

Customer::Customer(const std::string& surname, const std::string& name,
    const std::string& phone, double totalSpent)
    : Person(surname, name, phone), totalSpent_(totalSpent) {
    if (totalSpent < 0) {
        throw ValidationError("Накопленная сумма не может быть отрицательной");
    }
}

std::string Customer::describe() const {
    return fullName() + ", тел. " + phone() +
        ", накоплено: " + formatMoney(totalSpent_) +
        ", скидка: " + std::to_string(discountPercent()) + "%";
}

int Customer::discountPercent() const {
    return totalSpent_ >= THRESHOLD ? HIGH_DISCOUNT : LOW_DISCOUNT;
}