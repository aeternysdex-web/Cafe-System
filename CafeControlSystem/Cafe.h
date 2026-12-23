#pragma once
#include <string>
#include "MenuCatalog.h"
#include "OrderManager.h"
#include "PeopleDirectory.h"
#include "Repository.h"
#include "Table.h"

class DataStorage;

class Cafe {
    friend class DataStorage;
public:
    explicit Cafe(bool withDemoData = true);

    StaffDirectory& staff() { return staff_; }
    const StaffDirectory& staff() const { return staff_; }
    CustomerDirectory& customers() { return customers_; }
    const CustomerDirectory& customers() const { return customers_; }
    MenuCatalog& menu() { return menu_; }
    const MenuCatalog& menu() const { return menu_; }
    OrderManager& orders() { return orders_; }
    const OrderManager& orders() const { return orders_; }
    const Repository<Table>& tables() const { return tables_; }

    void selectEmployee(const std::string& phone, const std::string& password = "");
    void editEmployee(const std::string& phone, const std::string& surname, const std::string& name);
    void removeEmployee(const std::string& phone);

    void editCustomer(const std::string& oldPhone, const std::string& surname,
        const std::string& name, const std::string& newPhone);
    void removeCustomer(const std::string& phone);

    void editDish(const std::string& oldName, const Dish& updatedTemplate);

    void addTable(const std::string& name);
    void renameTable(const std::string& oldName, const std::string& newName);
    void removeTable(const std::string& name);

    void startOrder(const std::string& tableName);
    void editOrder(const std::string& tableName);
    void cancelOrder();
    void sendPrecheck();
    int payCurrentOrder();
    void payTable(const std::string& tableName);
    void releaseTable(const std::string& tableName);
    void moveTable(const std::string& from, const std::string& to);

private:
    Table& getTable(const std::string& name);
    void registerPayment(const Order& paidOrder);
    void resetDraft(const std::string& tableName);
    void loadDemoData();

    StaffDirectory staff_;
    CustomerDirectory customers_;
    MenuCatalog menu_;
    Repository<Table> tables_;
    OrderManager orders_;
};