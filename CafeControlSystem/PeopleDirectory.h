#pragma once
#include <memory>
#include <string>
#include "Person.h"
#include "Repository.h"

using EmployeePtr = std::shared_ptr<Employee>;

class DataStorage;

class StaffDirectory {
    friend class DataStorage;
public:
    const Repository<EmployeePtr>& all() const { return staff_; }
    bool isAdmin() const { return adminMode_; }
    const std::string& activePhone() const { return activePhone_; }

    void requireAdmin() const;
    Employee& get(const std::string& phone);
    const Employee& get(const std::string& phone) const;
    const Employee& select(const std::string& phone, const std::string& password = "");

    void add(const std::string& surname, const std::string& name, const std::string& phone);
    Employee& edit(const std::string& phone, const std::string& surname, const std::string& name);
    void remove(const std::string& phone, bool hasOrders);
    void loadDemoStaff();

private:
    Repository<EmployeePtr> staff_;
    bool adminMode_ = false;
    std::string activePhone_;
};

class CustomerDirectory {
    friend class DataStorage;
public:
    const Repository<Customer>& all() const { return customers_; }

    const Customer& findByPhonePart(const std::string& query) const;
    Customer* findPtr(const std::string& phone);
    Customer& get(const std::string& phone);

    void add(const std::string& surname, const std::string& name, const std::string& phone);
    Customer& edit(const std::string& oldPhone, const std::string& surname,
        const std::string& name, const std::string& newPhone);
    void remove(const std::string& phone);
    void loadDemoCustomers();

private:
    Repository<Customer> customers_;
};