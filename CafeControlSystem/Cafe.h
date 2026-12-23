#pragma once
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>
#include "Exceptions.h"
#include "Menu.h"
#include "Order.h"
#include "Person.h"
#include "Repository.h"
#include "Table.h"

using EmployeePtr = std::shared_ptr<Employee>;

struct EmployeeStat {
    std::string name;
    int receipts;
    double revenue;
};

struct ShiftReport {
    double revenue = 0;
    int receiptCount = 0;
    double discountSum = 0;
    double averageCheck = 0;
    double maxCheck = 0;
    double minCheck = 0;
    std::vector<EmployeeStat> employees;
    std::vector<std::pair<std::string, int>> topDishes;
    std::map<int, int> customersByDiscount;
    int openOrders = 0;
    int stoppedDishes = 0;
    int ingredientCount = 0;
};

class DataStorage;

class Cafe {
    friend class DataStorage;
public:
    explicit Cafe(bool withDemoData = true);

    const Repository<EmployeePtr>& staff() const { return staff_; }
    const Repository<Customer>& customers() const { return customers_; }
    const Repository<Category>& categories() const { return categories_; }
    const Repository<Table>& tables() const { return tables_; }
    const Repository<Order>& history() const { return history_; }
    const Repository<Order>& openOrders() const { return openOrders_; }
    const Order& currentOrder() const { return current_; }
    bool hasDraft() const { return draftActive_; }
    const Order* editedOrder() const;
    bool isEditingOrder() const { return editedOrder() != nullptr; }
    bool draftChanged() const;

    const Dish* findDish(const std::string& dishName) const;
    const Customer& findCustomerByPhonePart(const std::string& query) const;
    ShiftReport makeReport() const;
    std::vector<const Person*> allPeople() const;
    std::set<std::string> allIngredients() const;
    std::vector<const Dish*> findDishesByIngredient(const std::string& ingredient) const;

    void selectEmployee(const std::string& phone, const std::string& password = "");
    bool isAdmin() const { return adminMode_; }
    const std::string& activePhone() const { return activePhone_; }

    void addCategory(const std::string& name);
    void removeCategory(const std::string& name);
    void addDish(const std::string& categoryName, const Dish& dish);
    void removeDish(const std::string& dishName);
    void editDish(const std::string& oldName, const std::string& newName, double price,
        const std::vector<std::string>& ingredients, int amount, const std::string& unit,
        bool madeToOrder);
    void changeDishPortions(const std::string& dishName, int delta);
    void setDishStopped(const std::string& dishName, bool stopped);

    void addEmployee(const std::string& surname, const std::string& name, const std::string& phone);
    void editEmployee(const std::string& phone, const std::string& surname, const std::string& name);
    void removeEmployee(const std::string& phone);

    void addTable(const std::string& name);
    void renameTable(const std::string& oldName, const std::string& newName);
    void removeTable(const std::string& name);

    void addCustomer(const std::string& surname, const std::string& name, const std::string& phone);
    void editCustomer(const std::string& oldPhone, const std::string& surname,
        const std::string& name, const std::string& newPhone);
    void removeCustomer(const std::string& phone);

    void setOrderCustomer(const std::string& customerPhone);
    void clearOrderCustomer();
    void setOrderComment(const std::string& comment);
    void addToOrder(const std::string& dishName, int qty);
    void removeFromOrder(const std::string& dishName, int qty);
    void clearCurrentOrder();

    void startOrder(const std::string& tableName);
    void editOrder(const std::string& tableName);
    void cancelOrder();
    void sendPrecheck();
    int payCurrentOrder();
    void payTable(const std::string& tableName);
    void releaseTable(const std::string& tableName);
    void moveTable(const std::string& from, const std::string& to);

private:
    void requireAdmin() const;
    Dish* findDishPtr(const std::string& dishName);
    Dish& getDish(const std::string& dishName);
    Employee& getEmployee(const std::string& phone);
    Customer& getCustomer(const std::string& phone);
    Table& getTable(const std::string& name);
    void requireDraft() const;
    void resetDraft(const std::string& tableName);
    void registerPayment(const Order& paidOrder);
    void loadDemoData();

    Repository<EmployeePtr> staff_;
    Repository<Customer> customers_;
    Repository<Category> categories_;
    Repository<Table> tables_;
    Repository<Order> history_;
    Repository<Order> openOrders_;
    Order current_;
    bool draftActive_;
    int nextNumber_;
    bool adminMode_;
    std::string activePhone_;
};