#pragma once
#include <QString>
#include <QWidget>
#include <functional>
#include <string>
#include "UiUtils.h"

class Cafe;
class Combo;
class Dish;
class QGridLayout;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTableWidget;

struct OrderBrowseState {
    std::string openCategory;
    std::string infoDish;
    bool infoIsCombo = false;
};

class OrderPage : public QWidget {
public:
    OrderPage(Cafe& cafe, const UiCallbacks& callbacks, std::function<void()> onLeave,
        QWidget* parent = nullptr);

    void openNew(const std::string& tableName);
    void openEdit(const std::string& tableName);
    void clearSearchState();
    void leave();
    void refresh();

private:
    void buildUi();
    QWidget* buildLeftMenuBox();
    QWidget* buildRightCartBox();
    void resetOrderViewState();

    void populateCategories();
    void populateMenuItems();
    void populateSearchResults(const QString& query);
    void populateComboList();
    void populateCategoryDishes();
    void addDishItem(const Dish& dish, const QString& categoryTitle);
    void addComboItem(const Combo& combo, bool showTag);
    void populateCart();

    void showDishInfo(const std::string& name, bool isCombo);
    void sendPrecheck();
    void payOrder();
    void useCustomerFromEdit();
    void addCustomerToOrder();

    Cafe& cafe_;
    UiCallbacks callbacks_;
    std::function<void()> onLeave_;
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
    QTableWidget* orderTable_ = nullptr;
    QLabel* totalLabel_ = nullptr;
    QLineEdit* commentEdit_ = nullptr;
    QPushButton* precheckButton_ = nullptr;
    OrderBrowseState browse_;
};