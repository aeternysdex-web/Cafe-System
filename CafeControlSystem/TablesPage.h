#pragma once
#include <QStringList>
#include <QWidget>
#include <functional>
#include <string>
#include "UiUtils.h"

class Cafe;
class Order;
class Table;
class QComboBox;
class QGridLayout;
class QTableWidget;

struct TablesPageActions {
    std::function<void()> onOpenSettings;
    std::function<void(const std::string&)> onOpenOrder;
    std::function<void(const std::string&)> onEditOrder;
};

class TablesPage : public QWidget {
public:
    TablesPage(Cafe& cafe, const UiCallbacks& callbacks, TablesPageActions actions,
        QWidget* parent = nullptr);

    void refresh();

private:
    void buildUi();
    void refreshTablesGrid();
    void refreshCurrentOrders();
    const Order* orderOfTable(const Table& table) const;
    void tableClicked(const std::string& tableName);
    void showTableMenu(const std::string& tableName, QWidget* anchor);
    QStringList freeTableNames() const;
    void chooseTableForOrder();
    void moveTableDialog(const std::string& from);

    Cafe& cafe_;
    UiCallbacks callbacks_;
    TablesPageActions actions_;
    QComboBox* employeeBox_ = nullptr;
    QWidget* tablesContainer_ = nullptr;
    QGridLayout* tablesGrid_ = nullptr;
    QTableWidget* currentOrdersTable_ = nullptr;
};