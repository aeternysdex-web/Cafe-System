#pragma once
#include <QWidget>
#include <string>
#include "UiUtils.h"

class Cafe;
class Order;
class QGroupBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;

class CustomersTab : public QWidget {
public:
    CustomersTab(Cafe& cafe, const UiCallbacks& callbacks, QWidget* parent = nullptr);
    void refresh();

private:
    void buildUi();
    void addCustomerDialog();
    void editCustomerDialog(const std::string& phone);

    Cafe& cafe_;
    UiCallbacks callbacks_;
    QLineEdit* customerSearch_ = nullptr;
    QTableWidget* customersTable_ = nullptr;
    int sortColumn_ = 0;
    bool sortAsc_ = true;
};

class StaffTab : public QWidget {
public:
    StaffTab(Cafe& cafe, const UiCallbacks& callbacks, QWidget* parent = nullptr);
    void refresh();

private:
    void buildUi();
    void addStaffDialog();
    void editStaffDialog(const std::string& phone);

    Cafe& cafe_;
    UiCallbacks callbacks_;
    QLabel* staffInfo_ = nullptr;
    QPushButton* addStaffButton_ = nullptr;
    QTableWidget* staffTable_ = nullptr;
};

class TablesTab : public QWidget {
public:
    TablesTab(Cafe& cafe, const UiCallbacks& callbacks, QWidget* parent = nullptr);
    void refresh();

private:
    void buildUi();
    void renameTableDialog(const std::string& tableName);

    Cafe& cafe_;
    UiCallbacks callbacks_;
    QPushButton* addTableButton_ = nullptr;
    QTableWidget* tablesAdminTable_ = nullptr;
};

class OrdersTab : public QWidget {
public:
    OrdersTab(Cafe& cafe, const UiCallbacks& callbacks, QWidget* parent = nullptr);
    void refresh();

private:
    void buildUi();
    void showReceipt(int number);
    bool orderMatchesFilters(const Order& order) const;

    Cafe& cafe_;
    UiCallbacks callbacks_;
    QLabel* ordersSummary_ = nullptr;
    QLineEdit* ordersSearchEdit_ = nullptr;
    QLineEdit* ordersDateEdit_ = nullptr;
    QGroupBox* openOrdersBox_ = nullptr;
    QGroupBox* closedOrdersBox_ = nullptr;
    QLabel* receiptTitle_ = nullptr;
    QTableWidget* openOrdersTable_ = nullptr;
    QTableWidget* closedOrdersTable_ = nullptr;
    QPlainTextEdit* ordersPreview_ = nullptr;
};