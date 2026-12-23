#pragma once
#include <ostream>
#include <string>
#include <vector>

class Person {
public:
    Person(const std::string& surname, const std::string& name, const std::string& phone);
    virtual ~Person() = default;

    const std::string& surname() const { return surname_; }
    const std::string& name() const { return name_; }
    const std::string& phone() const { return phone_; }
    std::string fullName() const { return surname_ + " " + name_; }

    void setName(const std::string& surname, const std::string& name);

    virtual std::string type() const = 0;
    virtual std::string describe() const = 0;
    virtual double turnover() const = 0;

    friend bool operator==(const Person& a, const Person& b) { return a.phone_ == b.phone_; }
    friend bool operator!=(const Person& a, const Person& b) { return !(a == b); }
    friend std::ostream& operator<<(std::ostream& out, const Person& person) {
        return out << person.type() << ": " << person.describe();
    }

protected:
    Person(const Person&) = default;
    Person& operator=(const Person&) = default;
    Person(Person&&) noexcept = default;
    Person& operator=(Person&&) noexcept = default;

private:
    std::string surname_;
    std::string name_;
    std::string phone_;
};

class Employee : public Person {
public:
    Employee(const std::string& surname, const std::string& name, const std::string& phone);

    std::string type() const override { return "Сотрудник"; }
    std::string describe() const override;
    double turnover() const override { return revenue_; }

    virtual bool isAdmin() const { return false; }

    void addReceipt(int number, double amount);
    const std::vector<int>& receipts() const { return receipts_; }

private:
    std::vector<int> receipts_;
    double revenue_ = 0.0;
};

class Administrator : public Employee {
public:
    Administrator(const std::string& surname, const std::string& name,
        const std::string& phone, const std::string& password, bool isHashed = false);

    std::string type() const override { return "Администратор"; }
    std::string describe() const override;
    bool isAdmin() const override { return true; }

    bool checkPassword(const std::string& password) const;
    const std::string& passwordHash() const { return passwordHash_; }

private:
    std::string passwordHash_;
};

class Customer : public Person {
public:
    static constexpr double THRESHOLD = 500.0;
    static constexpr int LOW_DISCOUNT = 5;
    static constexpr int HIGH_DISCOUNT = 10;

    Customer(const std::string& surname, const std::string& name,
        const std::string& phone, double totalSpent = 0.0);

    std::string type() const override { return "Клиент"; }
    std::string describe() const override;
    double turnover() const override { return totalSpent_; }

    double totalSpent() const { return totalSpent_; }
    void addPurchase(double amount) { totalSpent_ += amount; }
    int discountPercent() const;

private:
    double totalSpent_;
};