#include "MenuCatalog.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include "Exceptions.h"
#include "Logger.h"

void MenuCatalog::requireAdmin(bool isAdmin) {
    if (!isAdmin) {
        throw AccessDeniedError("Это действие доступно только администратору. "
            "Выберите администратора в списке сотрудников и введите пароль");
    }
}

Dish* MenuCatalog::findDishPtr(const std::string& dishName) {
    for (auto& category : categories_.all()) {
        Dish* dish = category.findDish(dishName);
        if (dish != nullptr) return dish;
    }
    return nullptr;
}

const Dish* MenuCatalog::findDish(const std::string& dishName) const {
    for (const auto& category : categories_.all()) {
        const Dish* dish = category.findDish(dishName);
        if (dish != nullptr) return dish;
    }
    return nullptr;
}

Dish& MenuCatalog::getDish(const std::string& dishName) {
    Dish* dish = findDishPtr(dishName);
    if (dish == nullptr) throw NotFoundError("Блюдо «" + dishName + "» не найдено");
    return *dish;
}

const Combo* MenuCatalog::findCombo(const std::string& comboName) const {
    return combos_.findIf([&comboName](const Combo& c) { return c.name() == comboName; });
}

Combo& MenuCatalog::getCombo(const std::string& comboName) {
    Combo* combo = combos_.findIf([&comboName](const Combo& c) { return c.name() == comboName; });
    if (combo == nullptr) throw NotFoundError("Комбо «" + comboName + "» не найдено");
    return *combo;
}

double MenuCatalog::comboOriginalPrice(const Combo& combo) const {
    double sum = 0.0;
    for (const std::string& dishName : combo.dishNames()) {
        const Dish* dish = findDish(dishName);
        if (dish != nullptr) sum += dish->price();
    }
    return sum;
}

double MenuCatalog::comboFinalPrice(const Combo& combo) const {
    double raw = comboOriginalPrice(combo);
    return std::round(raw * (100 - combo.discountPercent())) / 100.0;
}

bool MenuCatalog::isComboAvailable(const Combo& combo) const {
    for (const std::string& dishName : combo.dishNames()) {
        const Dish* dish = findDish(dishName);
        if (dish == nullptr || dish->isStopped()) return false;
        if (!dish->isMadeToOrder() && dish->portions() <= 0) return false;
    }
    return true;
}

std::string MenuCatalog::comboStatusText(const Combo& combo) const {
    for (const std::string& dishName : combo.dishNames()) {
        const Dish* dish = findDish(dishName);
        if (dish == nullptr) return "блюдо «" + dishName + "» удалено из меню";
        if (dish->isStopped()) return "«" + dishName + "» в стоп-листе";
        if (!dish->isMadeToOrder() && dish->portions() <= 0)
            return "«" + dishName + "» закончилось";
    }
    return "доступно к заказу";
}

int MenuCatalog::pickRandomColorIndex() const {
    std::vector<bool> used(10, false);
    for (const auto& category : categories_.all()) {
        int idx = category.colorIndex();
        if (idx >= 0 && idx < 10) used[static_cast<std::size_t>(idx)] = true;
    }
    std::vector<int> candidates;
    for (int i = 0; i < 10; ++i) {
        if (!used[static_cast<std::size_t>(i)]) candidates.push_back(i);
    }
    if (candidates.empty()) {
        for (int i = 0; i < 10; ++i) candidates.push_back(i);
    }
    return candidates[categories_.size() % candidates.size()];
}

void MenuCatalog::ensureComboCategory() {
    if (categories_.findIf([](const Category& c) { return c.name() == COMBO_CATEGORY; }) == nullptr) {
        categories_.add(Category(COMBO_CATEGORY, pickRandomColorIndex()));
    }
}

void MenuCatalog::validateComboDishes(const Combo& combo) const {
    for (const std::string& dishName : combo.dishNames()) {
        if (findDish(dishName) == nullptr)
            throw NotFoundError("Блюдо «" + dishName + "» из комбо не найдено в меню");
    }
}

std::set<std::string, std::less<>> MenuCatalog::allIngredients() const {
    std::set<std::string, std::less<>> result;
    for (const auto& category : categories_.all()) {
        for (const auto& dish : category.dishes()) {
            result.insert(dish.ingredients().begin(), dish.ingredients().end());
        }
    }
    return result;
}

std::vector<const Dish*> MenuCatalog::findDishesByIngredient(const std::string& ingredient) const {
    std::vector<const Dish*> result;
    for (const auto& category : categories_.all()) {
        for (const auto& dish : category.dishes()) {
            const auto& list = dish.ingredients();
            if (std::find(list.begin(), list.end(), ingredient) != list.end())
                result.push_back(&dish);
        }
    }
    return result;
}

void MenuCatalog::addCategory(bool isAdmin, const std::string& name) {
    requireAdmin(isAdmin);
    Category category(name, pickRandomColorIndex());
    if (category.name() == COMBO_CATEGORY)
        throw RuleViolationError("Категория «Комбо» создаётся автоматически при добавлении комбо-наборов");
    if (categories_.findIf([&category](const Category& c) { return c.name() == category.name(); }))
        throw DuplicateError("Категория «" + category.name() + "» уже есть");
    categories_.add(category);
    Logger::write("Добавлена категория «" + category.name() + "»");
}

void MenuCatalog::removeCategory(bool isAdmin, const std::string& name) {
    requireAdmin(isAdmin);
    if (name == COMBO_CATEGORY && !combos_.empty())
        throw RuleViolationError("Нельзя удалить категорию «Комбо», пока есть сохранённые комбо-наборы");
    int index = categories_.indexIf([&name](const Category& c) { return c.name() == name; });
    if (index < 0) throw NotFoundError("Категория «" + name + "» не найдена");
    categories_.removeAt(static_cast<std::size_t>(index));
    Logger::write("Удалена категория «" + name + "»");
}

void MenuCatalog::addDish(bool isAdmin, const std::string& categoryName, const Dish& dish) {
    requireAdmin(isAdmin);
    if (categoryName == COMBO_CATEGORY)
        throw RuleViolationError("В категорию «Комбо» добавляются только комбо-наборы");
    if (findDish(dish.name()) != nullptr)
        throw DuplicateError("Блюдо «" + dish.name() + "» уже есть в меню");
    Category* category = categories_.findIf(
        [&categoryName](const Category& c) { return c.name() == categoryName; });
    if (category == nullptr) throw NotFoundError("Категория «" + categoryName + "» не найдена");
    category->addDish(dish);
    Logger::write("Добавлено блюдо «" + dish.name() + "»");
}

void MenuCatalog::removeDish(bool isAdmin, const std::string& dishName) {
    requireAdmin(isAdmin);
    for (const auto& combo : combos_.all()) {
        const auto& names = combo.dishNames();
        if (std::find(names.begin(), names.end(), dishName) != names.end()) {
            throw RuleViolationError("Блюдо «" + dishName + "» входит в комбо «" + combo.name() +
                "». Сначала измените или удалите комбо");
        }
    }
    for (auto& category : categories_.all()) {
        if (category.removeDish(dishName)) {
            Logger::write("Удалено блюдо «" + dishName + "»");
            return;
        }
    }
    throw NotFoundError("Блюдо «" + dishName + "» не найдено");
}

bool MenuCatalog::editDish(bool isAdmin, const std::string& oldName, const Dish& updatedTemplate) {
    requireAdmin(isAdmin);
    Dish& dish = getDish(oldName);
    Dish updated(updatedTemplate.name(), updatedTemplate.price(), updatedTemplate.ingredients(),
        dish.portions(), updatedTemplate.amount(), updatedTemplate.unit(), updatedTemplate.isMadeToOrder());
    updated.setStopped(dish.isStopped());
    if (updated.name() != oldName && findDish(updated.name()) != nullptr)
        throw DuplicateError("Блюдо «" + updated.name() + "» уже есть в меню");
    dish = updated;
    if (dish.name() != oldName) {
        for (auto& combo : combos_.all())
            combo.renameDish(oldName, dish.name());
        Logger::write("Изменено блюдо «" + oldName + "» -> «" + dish.name() + "»");
        return true;
    }
    Logger::write("Изменено блюдо «" + dish.name() + "»");
    return false;
}

void MenuCatalog::changeDishPortions(const std::string& dishName, int delta) {
    Dish& dish = getDish(dishName);
    if (dish.isMadeToOrder())
        throw RuleViolationError("Блюдо «" + dishName + "» готовится под заказ, остаток для него не ведётся");
    if (dish.portions() + delta < 0)
        throw RuleViolationError("Остаток не может быть меньше нуля");
    dish.setPortions(dish.portions() + delta);
}

void MenuCatalog::setDishStopped(const std::string& dishName, bool stopped) {
    getDish(dishName).setStopped(stopped);
    Logger::write(std::string("Блюдо «") + dishName + (stopped ? "» в стоп-листе" : "» убрано из стоп-листа"));
}

void MenuCatalog::addCombo(bool isAdmin, const Combo& combo) {
    requireAdmin(isAdmin);
    if (findCombo(combo.name()) != nullptr)
        throw DuplicateError("Комбо «" + combo.name() + "» уже существует");
    validateComboDishes(combo);
    ensureComboCategory();
    combos_.add(combo);
    Logger::write("Создано комбо «" + combo.name() + "» (" + combo.dishesText() +
        ", скидка " + std::to_string(combo.discountPercent()) + "%)");
}

void MenuCatalog::editCombo(bool isAdmin, const std::string& oldName, const Combo& updated) {
    requireAdmin(isAdmin);
    Combo& existing = getCombo(oldName);
    if (updated.name() != oldName && findCombo(updated.name()) != nullptr)
        throw DuplicateError("Комбо «" + updated.name() + "» уже существует");
    validateComboDishes(updated);
    existing = updated;
    Logger::write(updated.name() != oldName
        ? "Изменено комбо «" + oldName + "» -> «" + updated.name() + "»"
        : "Изменено комбо «" + updated.name() + "»");
}

void MenuCatalog::removeCombo(bool isAdmin, const std::string& name) {
    requireAdmin(isAdmin);
    int index = combos_.indexIf([&name](const Combo& c) { return c.name() == name; });
    if (index < 0) throw NotFoundError("Комбо «" + name + "» не найдено");
    combos_.removeAt(static_cast<std::size_t>(index));
    if (combos_.empty()) {
        int catIdx = categories_.indexIf([](const Category& c) {
            return c.name() == COMBO_CATEGORY && c.dishes().empty();
            });
        if (catIdx >= 0) categories_.removeAt(static_cast<std::size_t>(catIdx));
    }
    Logger::write("Удалено комбо «" + name + "»");
}

void MenuCatalog::loadDemoMenu() {
    Category salads("Салаты", 5);
    salads.addDish(Dish("Цезарь", 7.50, { "курица", "салат романо", "пармезан", "сухарики", "соус" }, 10, 220, "г"));
    salads.addDish(Dish("Греческий", 6.50, { "огурец", "томат", "фета", "оливки" }, 8, 200, "г"));
    salads.addDish(Dish("Оливье", 5.50, { "картофель", "колбаса", "яйцо", "горошек", "огурец", "майонез" }, 12, 180, "г"));
    salads.addDish(Dish("Салат с тунцом", 8.50, { "тунец", "микс салата", "яйцо", "томаты черри", "масло" }, 6, 210, "г"));
    salads.addDish(Dish("Винегрет", 4.00, { "свёкла", "морковь", "картофель", "квашеная капуста", "масло" }, 10, 180, "г"));
    categories_.add(salads);

    Category mainDishes("Горячие блюда", 2);
    mainDishes.addDish(Dish("Паста Карбонара", 11.00, { "спагетти", "бекон", "сливки", "яичный желток", "пармезан" }, 0, 300, "г", true));
    mainDishes.addDish(Dish("Куриная котлета", 6.00, { "куриное филе", "лук", "сухари", "специи" }, 0, 120, "г", true));
    mainDishes.addDish(Dish("Сырники", 6.50, { "творог", "яйцо", "мука", "сахар", "сметана" }, 0, 200, "г", true));
    categories_.add(mainDishes);

    Category sides("Гарниры", 9);
    sides.addDish(Dish("Картофельное пюре", 3.00, { "картофель", "молоко", "масло" }, 0, 150, "г", true));
    sides.addDish(Dish("Рис", 2.50, { "рис", "соль" }, 0, 150, "г", true));
    sides.addDish(Dish("Гречка", 2.50, { "гречневая крупа", "масло", "соль" }, 0, 150, "г", true));
    sides.addDish(Dish("Овощи на гриле", 5.00, { "кабачок", "баклажан", "перец", "шампиньоны" }, 0, 180, "г", true));
    sides.addDish(Dish("Картофель фри", 4.50, { "картофель", "масло", "соль" }, 0, 130, "г", true));
    categories_.add(sides);

    Category hot("Горячие напитки", 8);
    hot.addDish(Dish("Капучино", 4.00, { "эспрессо", "молоко" }, 0, 250, "мл", true));
    hot.addDish(Dish("Американо", 3.00, { "эспрессо", "вода" }, 0, 200, "мл", true));
    hot.addDish(Dish("Латте", 4.50, { "эспрессо", "молоко", "молочная пена" }, 0, 300, "мл", true));
    hot.addDish(Dish("Раф ванильный", 5.50, { "эспрессо", "сливки", "ванильный сахар" }, 0, 300, "мл", true));
    hot.addDish(Dish("Какао", 4.00, { "какао-порошок", "молоко", "сахар" }, 0, 250, "мл", true));
    hot.addDish(Dish("Чай", 2.00, { "чай", "вода" }, 0, 300, "мл", true));
    categories_.add(hot);

    Category cold("Холодные напитки", 0);
    cold.addDish(Dish("Лимонад", 3.50, { "лимон", "сахар", "газированная вода" }, 15, 400, "мл"));
    cold.addDish(Dish("Морс", 3.00, { "ягоды", "сахар", "вода" }, 15, 300, "мл"));
    cold.addDish(Dish("Айс латте", 5.00, { "эспрессо", "холодное молоко", "лёд" }, 0, 350, "мл", true));
    cold.addDish(Dish("Бамбл кофе", 5.50, { "эспрессо", "апельсиновый сок", "карамельный сироп", "лёд" }, 0, 350, "мл", true));
    cold.addDish(Dish("Смузи ягодный", 6.00, { "клубника", "малина", "банан", "йогурт" }, 8, 300, "мл"));
    categories_.add(cold);

    Category desserts("Десерты", 3);
    desserts.addDish(Dish("Чизкейк Нью-Йорк", 7.00, { "сливочный сыр", "печенье", "сливки", "сахар" }, 8, 130, "г"));
    desserts.addDish(Dish("Медовик", 6.50, { "мёд", "мука", "сметанный крем", "яйцо" }, 10, 140, "г"));
    desserts.addDish(Dish("Круассан с шоколадом", 4.50, { "слоёное тесто", "масло", "тёмный шоколад" }, 12, 90, "г"));
    desserts.addDish(Dish("Тирамису", 7.50, { "маскарпоне", "печенье савоярди", "эспрессо", "какао" }, 6, 150, "г"));
    categories_.add(desserts);

    Category winter("Зимнее меню", 1);
    winter.addDish(Dish("Глинтвейн безалкогольный", 6.50, { "виноградный сок", "яблоко", "корица", "гвоздика", "апельсин" }, 0, 300, "мл", true));
    winter.addDish(Dish("Горячий шоколад", 5.00, { "тёмный шоколад", "молоко", "сливки" }, 0, 250, "мл", true));
    winter.addDish(Dish("Облепиховый чай", 4.50, { "облепиха", "имбирь", "мёд", "вода" }, 0, 400, "мл", true));
    winter.addDish(Dish("Тыквенный крем-суп", 7.00, { "тыква", "сливки", "лук", "специи" }, 0, 300, "г", true));
    winter.addDish(Dish("Имбирный пряник", 3.00, { "мука", "имбирь", "мёд", "корица" }, 20, 80, "г"));
    categories_.add(winter);
}