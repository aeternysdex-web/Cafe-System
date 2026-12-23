#pragma once
#include <string>
#include "MenuCatalog.h"
#include "Order.h"
#include "PeopleDirectory.h"
#include "Repository.h"

class DataStorage;

class OrderManager {
    friend class DataStorage;
public:
    const Repository<Order>& history() const { return history_; }
    const Repository<Order>& openOrders() const { return openOrders_; }
    const Order& current() const { return current_; }
    bool hasDraft() const { return draftActive_; }
    const Order* editedOrder() const;
    bool isEditingOrder() const { return editedOrder() != nullptr; }
    bool draftChanged() const;

    void setCustomer(const Customer& customer);
    void clearCustomer();
    void setComment(const std::string& comment);

    void addToOrder(MenuCatalog& menu, const std::string& dishName, int qty);
    void removeFromOrder(MenuCatalog& menu, const std::string& dishName, int qty);
    void addComboToOrder(MenuCatalog& menu, const std::string& comboName, int qty);
    void removeComboFromOrder(MenuCatalog& menu, const std::string& comboName, int qty);
    void clearCurrentOrder(MenuCatalog& menu);

    void beginDraft(const std::string& tableName, const Employee& employee);
    void beginEdit(int orderNumber, const std::string& tableName);
    void cancelOrder(MenuCatalog& menu, const Employee* activeEmployee);
    void finishDraft(const Employee* activeEmployee);
    Order& preparePrecheck(bool& isExisting);
    Order takePaidCurrent(bool editing, int& outNumber);
    Order takeOpenOrder(int orderNumber, const std::string& tableName);
    void archivePaid(const Order& paidOrder);
    void resetDraft(const std::string& tableName, const Employee* activeEmployee);

    void syncEmployee(const Employee& employee);
    void syncCustomerIfMatches(const std::string& oldPhone, const Customer& customer);
    void clearCustomerIfMatches(const std::string& phone);
    void renameDishInOpenOrders(const std::string& oldName, const std::string& newName);
    void renameTableInOpenOrder(int orderNumber, const std::string& newTableName);
    bool hasOrdersForEmployee(const std::string& phone) const;
    void requireDraft() const;

private:
    Repository<Order> history_;
    Repository<Order> openOrders_;
    Order current_{ 1 };
    bool draftActive_ = false;
    int nextNumber_ = 1;
};