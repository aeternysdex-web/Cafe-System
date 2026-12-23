#pragma once
#include <QString>
#include <QWidget>
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "UiUtils.h"

class Cafe;
class Category;
class Combo;
class Dish;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

class MenuTab : public QWidget {
public:
    MenuTab(Cafe& cafe, const UiCallbacks& callbacks,
        std::function<void(const std::string&)> onEditCombo, QWidget* parent = nullptr);

    void resetSelection();
    void refresh();

private:
    void buildUi();
    void addDishDialog();
    void editDishDialog(const std::string& dishName);
    void populateCategories(bool admin);
    void populateDishes(bool admin, const Category* selected);
    void collectDishes(const QString& query, const Category* selected,
        std::vector<std::pair<const Category*, const Dish*>>& out) const;
    void collectMatchingCombos(const QString& query, std::vector<const Combo*>& out) const;
    void addDishRow(int row, const Category& category, const Dish& dish, bool admin);
    void addComboRow(int row, const Combo& combo, bool admin);

    Cafe& cafe_;
    UiCallbacks callbacks_;
    std::function<void(const std::string&)> onEditCombo_;
    QLabel* menuNotice_ = nullptr;
    QLineEdit* menuSearch_ = nullptr;
    QLineEdit* menuCategoryEdit_ = nullptr;
    QPushButton* addCategoryButton_ = nullptr;
    QPushButton* addDishButton_ = nullptr;
    QTableWidget* menuCategories_ = nullptr;
    QLabel* menuDishesTitle_ = nullptr;
    QTableWidget* menuDishes_ = nullptr;
    std::string menuCategory_;
};