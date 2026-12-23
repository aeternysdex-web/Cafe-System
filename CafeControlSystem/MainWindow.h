#pragma once
#include <QColor>
#include <QMainWindow>
#include <QString>
#include <QStringList>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Cafe.h"

class QStackedWidget;
class QTabWidget;
class QComboBox;
class QLineEdit;
class QLabel;
class QListWidget;
class QTableWidget;
class QPlainTextEdit;
class QPushButton;
class QGridLayout;
class QGroupBox;
class QCloseEvent;
class OrderTable;

struct RowButton {
    QString text;
    std::function<void()> action;
    bool enabled = true;
    bool danger = false;
    bool primary = false;
};

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    QWidget* buildTablesPage();
    QWidget* buildOrderPage();
    QWidget* buildSettingsPage();
    QWidget* buildMenuTab();
    QWidget* buildCustomersTab();
    QWidget* buildStaffTab();
    QWidget* buildTablesTab();
    QWidget* buildOrdersTab();
    QWidget* buildComboTab();
    void buildFileMenu();

    void refreshAll();
    void refreshTables();
    void refreshOrderPage();
    void populateOrderCategories();
    void populateOrderMenuItems();
    void populateOrderSearchResults(const QString& query);
    void populateOrderComboList();
    void populateOrderCategoryDishes();
    void addOrderDishItem(const Dish& dish, const QString& categoryTitle);
    void addOrderComboItem(const Combo& combo, bool showTag);
    void populateOrderCart();

    void refreshSettingsAccess();
    void refreshMenu();
    void populateMenuCategories(bool admin);
    void populateMenuDishes(bool admin, const Category* selected);
    void collectMenuDishes(const QString& query, const Category* selected,
        std::vector<std::pair<const Category*, const Dish*>>& out) const;
    void addMenuDishRow(int row, const Category& category, const Dish& dish, bool admin);
    void addMenuComboRow(int row, const Combo& combo, bool admin);

    void refreshCustomers();
    void refreshStaff();
    void refreshTablesTab();
    void refreshOrders();
    void refreshComboTab();
    void populatePopularityList();
    void populateComboSuggestions(bool admin);
    void populateSavedCombos(bool admin);

    void showDishInfo(const std::string& name, bool isCombo);
    void showDishPopularityInfo(const std::string& dishName);
    void showSuggestionInfo(int index);
    void showReceipt(int number);
    bool orderMatchesFilters(const Order& order) const;

    void tableClicked(const std::string& tableName);
    void showTableMenu(const std::string& tableName, QWidget* anchor);
    void chooseTableForOrder();
    void moveTableDialog(const std::string& from);
    void openOrderFor(const std::string& tableName);
    void editOrderFor(const std::string& tableName);
    void leaveOrder();
    void sendPrecheck();
    void payOrder();
    void chooseEmployee(const std::string& phone);
    void useCustomerFromEdit();
    void addCustomerToOrder();
    QStringList freeTableNames() const;
    const Order* orderOfTable(const Table& table) const;

    void addCustomerDialog();
    void editCustomerDialog(const std::string& phone);
    void addStaffDialog();
    void editStaffDialog(const std::string& phone);
    void addDishDialog();
    void editDishDialog(const std::string& dishName);
    void renameTableDialog(const std::string& tableName);
    void createComboDialog(const std::vector<std::string>& initialDishes = {},
        const QString& suggestedName = QString());
    void editComboDialog(const std::string& comboName);

    void saveData(const std::filesystem::path& path);
    void loadData(const std::filesystem::path& path);
    void selectFirstRegularEmployee();

    void later(std::function<void()> action);
    void act(std::function<void()> action);
    template <typename Action>
    bool run(const Action& action);
    QWidget* rowButtons(const std::vector<RowButton>& buttons);
    QWidget* stepper(int value, const std::function<void()>& onMinus,
        const std::function<void()>& onPlus);
    bool askPerson(const QString& title, QString& surname, QString& name,
        QString& phone, bool phoneEditable);
    bool askCombo(const QString& title, QString& name,
        std::vector<std::string>& dishNames, int& discountPercent);
    QColor categoryColor(const std::string& categoryName) const;

    Cafe cafe_;
    std::filesystem::path dataPath_;

    QStackedWidget* screens_ = nullptr;
    QComboBox* employeeBox_ = nullptr;
    QWidget* tablesContainer_ = nullptr;
    QGridLayout* tablesGrid_ = nullptr;
    QTableWidget* currentOrdersTable_ = nullptr;

    QLabel* orderTitle_ = nullptr;
    QLineEdit* orderDishSearch_ = nullptr;
    QStackedWidget* cashStack_ = nullptr;
    QWidget* categoryContainer_ = nullptr;
    QGridLayout* categoryGrid_ = nullptr;
    QLabel* openCategoryLabel_ = nullptr;
    QListWidget* dishList_ = nullptr;
    QLabel* dishInfo_ = nullptr;
    QLineEdit* customerPhoneEdit_ = nullptr;
    QLabel* customerLabel_ = nullptr;
    OrderTable* orderTable_ = nullptr;
    QLabel* totalLabel_ = nullptr;
    QLineEdit* commentEdit_ = nullptr;
    QPushButton* precheckButton_ = nullptr;
    std::string openCategory_;
    std::string infoDish_;
    bool infoIsCombo_ = false;

    QTabWidget* settingsTabs_ = nullptr;

    QLabel* menuNotice_ = nullptr;
    QLineEdit* menuSearch_ = nullptr;
    QLineEdit* menuCategoryEdit_ = nullptr;
    QPushButton* addCategoryButton_ = nullptr;
    QPushButton* addDishButton_ = nullptr;
    QTableWidget* menuCategories_ = nullptr;
    QLabel* menuDishesTitle_ = nullptr;
    QTableWidget* menuDishes_ = nullptr;
    std::string menuCategory_;

    QLineEdit* customerSearch_ = nullptr;
    QTableWidget* customersTable_ = nullptr;
    int customerSortColumn_ = 0;
    bool customerSortAsc_ = true;

    QLabel* staffInfo_ = nullptr;
    QPushButton* addStaffButton_ = nullptr;
    QTableWidget* staffTable_ = nullptr;

    QPushButton* addTableButton_ = nullptr;
    QTableWidget* tablesAdminTable_ = nullptr;

    QLabel* ordersSummary_ = nullptr;
    QLineEdit* ordersSearchEdit_ = nullptr;
    QLineEdit* ordersDateEdit_ = nullptr;
    QGroupBox* openOrdersBox_ = nullptr;
    QGroupBox* closedOrdersBox_ = nullptr;
    QLabel* receiptTitle_ = nullptr;
    QTableWidget* openOrdersTable_ = nullptr;
    QTableWidget* closedOrdersTable_ = nullptr;
    QPlainTextEdit* ordersPreview_ = nullptr;

    QLabel* comboNotice_ = nullptr;
    QLabel* comboSummary_ = nullptr;
    QLabel* dishPopularityHint_ = nullptr;
    QLabel* dishPopularityEmpty_ = nullptr;
    QListWidget* dishPopularityList_ = nullptr;
    QLabel* comboSuggestionsHint_ = nullptr;
    QLabel* comboSuggestionsEmpty_ = nullptr;
    QTableWidget* comboSuggestionsTable_ = nullptr;
    QPushButton* addComboButton_ = nullptr;
    QLabel* savedCombosEmpty_ = nullptr;
    QTableWidget* savedCombosTable_ = nullptr;
    SalesAnalysis lastAnalysis_;
};