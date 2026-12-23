#pragma once
#include <functional>
#include <set>
#include <string>
#include <vector>
#include "Combo.h"
#include "Menu.h"
#include "Repository.h"

class DataStorage;

class MenuCatalog {
    friend class DataStorage;
public:
    static constexpr const char* COMBO_CATEGORY = "Комбо";

    const Repository<Category>& categories() const { return categories_; }
    const Repository<Combo>& combos() const { return combos_; }

    const Dish* findDish(const std::string& dishName) const;
    Dish* findDishPtr(const std::string& dishName);
    Dish& getDish(const std::string& dishName);
    const Combo* findCombo(const std::string& comboName) const;
    Combo& getCombo(const std::string& comboName);

    double comboOriginalPrice(const Combo& combo) const;
    double comboFinalPrice(const Combo& combo) const;
    bool isComboAvailable(const Combo& combo) const;
    std::string comboStatusText(const Combo& combo) const;

    std::set<std::string, std::less<>> allIngredients() const;
    std::vector<const Dish*> findDishesByIngredient(const std::string& ingredient) const;

    void addCategory(bool isAdmin, const std::string& name);
    void removeCategory(bool isAdmin, const std::string& name);
    void addDish(bool isAdmin, const std::string& categoryName, const Dish& dish);
    void removeDish(bool isAdmin, const std::string& dishName);
    bool editDish(bool isAdmin, const std::string& oldName, const Dish& updatedTemplate);
    void changeDishPortions(const std::string& dishName, int delta);
    void setDishStopped(const std::string& dishName, bool stopped);

    void addCombo(bool isAdmin, const Combo& combo);
    void editCombo(bool isAdmin, const std::string& oldName, const Combo& updated);
    void removeCombo(bool isAdmin, const std::string& name);

    void validateComboDishes(const Combo& combo) const;
    void ensureComboCategory();
    int pickRandomColorIndex() const;
    void loadDemoMenu();

private:
    static void requireAdmin(bool isAdmin);

    Repository<Category> categories_;
    Repository<Combo> combos_;
};