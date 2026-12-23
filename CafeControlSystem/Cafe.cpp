#include "Cafe.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <set>
#include "Logger.h"
#include "Utils.h"

namespace {

    void addTriplesFrom(const std::vector<std::string>& sorted, std::size_t first, std::size_t second,
        std::map<std::vector<std::string>, int>& comboCounts) {
        for (std::size_t k = second + 1; k < sorted.size(); ++k) {
            ++comboCounts[{ sorted[first], sorted[second], sorted[k] }];
        }
    }

    void addOrderCombinations(const std::vector<std::string>& sorted,
        std::map<std::vector<std::string>, int>& comboCounts) {
        for (std::size_t i = 0; i < sorted.size(); ++i) {
            for (std::size_t j = i + 1; j < sorted.size(); ++j) {
                ++comboCounts[{ sorted[i], sorted[j] }];
                addTriplesFrom(sorted, i, j, comboCounts);
            }
        }
    }

    std::vector<DishPopularity> buildDishPopularity(
        const std::map<std::string, int, std::less<>>& portionsByDish,
        const std::map<std::string, int, std::less<>>& receiptsByDish) {
        std::vector<DishPopularity> popularity;
        for (const auto& [dishName, portions] : portionsByDish) {
            DishPopularity stat;
            stat.dishName = dishName;
            stat.portionsSold = portions;
            auto it = receiptsByDish.find(dishName);
            stat.receiptCount = (it != receiptsByDish.end()) ? it->second : 0;
            popularity.push_back(stat);
        }
        std::sort(popularity.begin(), popularity.end(),
            [](const DishPopularity& a, const DishPopularity& b) {
                if (a.receiptCount != b.receiptCount) return a.receiptCount > b.receiptCount;
                if (a.portionsSold != b.portionsSold) return a.portionsSold > b.portionsSold;
                return a.dishName < b.dishName;
            });
        return popularity;
    }

    std::string classifyPopularity(int coPurchaseCount, double averageFrequency) {
        if (averageFrequency >= 60.0 || (coPurchaseCount >= 5 && averageFrequency >= 40.0)) {
            return "Высокая";
        }
        if (averageFrequency >= 35.0 || coPurchaseCount >= 3) {
            return "Средняя";
        }
        return "Базовая";
    }

    ComboSuggestion buildSuggestion(const std::vector<std::string>& dishNames, int coPurchaseCount,
        const std::map<std::string, int, std::less<>>& receiptsByDish) {
        ComboSuggestion suggestion;
        suggestion.dishNames = dishNames;
        suggestion.coPurchaseCount = coPurchaseCount;
        double freqSum = 0.0;
        for (const std::string& dishName : dishNames) {
            auto it = receiptsByDish.find(dishName);
            int dishReceipts = (it != receiptsByDish.end()) ? it->second : 0;
            double freq = dishReceipts > 0 ? (100.0 * coPurchaseCount / dishReceipts) : 0.0;
            suggestion.dishFrequencies.emplace_back(dishName, freq);
            freqSum += freq;
        }
        suggestion.averageFrequency = dishNames.empty()
            ? 0.0
            : freqSum / static_cast<double>(dishNames.size());
        suggestion.popularityLabel = classifyPopularity(coPurchaseCount, suggestion.averageFrequency);
        return suggestion;
    }

}

Cafe::Cafe(bool withDemoData) {
    if (withDemoData) loadDemoData();
}

void Cafe::loadDemoData() {
    staff_.add(std::make_shared<Administrator>("Кузнецов", "Павел", "+375290000000", "admin123"));
    staff_.add(std::make_shared<Employee>("Петров", "Иван", "+375291111111"));
    staff_.add(std::make_shared<Employee>("Сидорова", "Анна", "+375292222222"));
    staff_.add(std::make_shared<Employee>("Войнах", "Даша", "+375445107959"));

    customers_.add(Customer("Ким", "Мария", "+375293333333", 480.0));
    customers_.add(Customer("Новик", "Олег", "+375294444444", 0.0));
    customers_.add(Customer("Голякевич", "Катя", "+375333638022", 1100.0));

    for (int i = 1; i <= 8; ++i) tables_.add(Table("Стол " + std::to_string(i)));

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

void Cafe::requireAdmin() const {
    if (!adminMode_)
        throw AccessDeniedError("Это действие доступно только администратору. "
            "Выберите администратора в списке сотрудников и введите пароль");
}

void Cafe::requireDraft() const {
    if (!draftActive_) throw RuleViolationError("Оформление заказа не открыто");
}

Dish* Cafe::findDishPtr(const std::string& dishName) {
    for (auto& category : categories_.all()) {
        Dish* dish = category.findDish(dishName);
        if (dish != nullptr) return dish;
    }
    return nullptr;
}

const Dish* Cafe::findDish(const std::string& dishName) const {
    for (const auto& category : categories_.all()) {
        const Dish* dish = category.findDish(dishName);
        if (dish != nullptr) return dish;
    }
    return nullptr;
}

const Combo* Cafe::findCombo(const std::string& comboName) const {
    return combos_.findIf([&comboName](const Combo& c) { return c.name() == comboName; });
}

const Customer& Cafe::findCustomerByPhonePart(const std::string& query) const {
    std::string clean = trim(query);
    if (clean.empty()) throw ValidationError("Введите телефон клиента");
    auto matches = [&clean](const Customer& c) { return c.phone().find(clean) != std::string::npos; };
    int matchesCount = countIf(customers_.all(), matches);
    if (matchesCount == 0) throw NotFoundError("Клиент с таким телефоном не найден");
    if (matchesCount > 1) throw ValidationError("Найдено несколько клиентов, введите номер полностью");
    return *customers_.findIf(matches);
}

Dish& Cafe::getDish(const std::string& dishName) {
    Dish* dish = findDishPtr(dishName);
    if (dish == nullptr) throw NotFoundError("Блюдо «" + dishName + "» не найдено");
    return *dish;
}

Combo& Cafe::getCombo(const std::string& comboName) {
    Combo* combo = combos_.findIf([&comboName](const Combo& c) { return c.name() == comboName; });
    if (combo == nullptr) throw NotFoundError("Комбо «" + comboName + "» не найдено");
    return *combo;
}

int Cafe::pickRandomColorIndex() const {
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

void Cafe::ensureComboCategory() {
    if (categories_.findIf([](const Category& c) { return c.name() == COMBO_CATEGORY; }) == nullptr) {
        categories_.add(Category(COMBO_CATEGORY, pickRandomColorIndex()));
    }
}

void Cafe::validateComboDishes(const Combo& combo) const {
    for (const std::string& dishName : combo.dishNames()) {
        if (findDish(dishName) == nullptr)
            throw NotFoundError("Блюдо «" + dishName + "» из комбо не найдено в меню");
    }
}

Employee& Cafe::getEmployee(const std::string& phone) {
    const EmployeePtr* slot = staff_.findIf([&phone](const EmployeePtr& e) { return e->phone() == phone; });
    if (slot == nullptr) throw NotFoundError("Сотрудник с телефоном " + phone + " не найден");
    return **slot;
}

Customer& Cafe::getCustomer(const std::string& phone) {
    Customer* customer = customers_.findIf([&phone](const Customer& c) { return c.phone() == phone; });
    if (customer == nullptr) throw NotFoundError("Клиент с телефоном " + phone + " не найден");
    return *customer;
}

Table& Cafe::getTable(const std::string& name) {
    Table* table = tables_.findIf([&name](const Table& t) { return t.name() == name; });
    if (table == nullptr) throw NotFoundError("Стол «" + name + "» не найден");
    return *table;
}

void Cafe::resetDraft(const std::string& tableName) {
    current_ = Order(nextNumber_);
    if (!activePhone_.empty()) current_.setEmployee(getEmployee(activePhone_));
    current_.setTable(tableName);
}

double Cafe::comboOriginalPrice(const Combo& combo) const {
    double sum = 0.0;
    for (const std::string& dishName : combo.dishNames()) {
        const Dish* dish = findDish(dishName);
        if (dish != nullptr) sum += dish->price();
    }
    return sum;
}

double Cafe::comboFinalPrice(const Combo& combo) const {
    double raw = comboOriginalPrice(combo);
    return std::round(raw * (100 - combo.discountPercent())) / 100.0;
}

bool Cafe::isComboAvailable(const Combo& combo) const {
    for (const std::string& dishName : combo.dishNames()) {
        const Dish* dish = findDish(dishName);
        if (dish == nullptr || dish->isStopped()) return false;
        if (!dish->isMadeToOrder() && dish->portions() <= 0) return false;
    }
    return true;
}

std::string Cafe::comboStatusText(const Combo& combo) const {
    for (const std::string& dishName : combo.dishNames()) {
        const Dish* dish = findDish(dishName);
        if (dish == nullptr) return "блюдо «" + dishName + "» удалено из меню";
        if (dish->isStopped()) return "«" + dishName + "» в стоп-листе";
        if (!dish->isMadeToOrder() && dish->portions() <= 0)
            return "«" + dishName + "» закончилось";
    }
    return "доступно к заказу";
}

void Cafe::selectEmployee(const std::string& phone, const std::string& password) {
    const Employee& employee = getEmployee(phone);
    if (employee.isAdmin()) {
        const auto* admin = dynamic_cast<const Administrator*>(&employee);
        if (admin == nullptr || !admin->checkPassword(password)) {
            Logger::write("Неудачная попытка входа администратора " + employee.fullName());
            throw AccessDeniedError("Неверный пароль администратора");
        }
    }
    current_.setEmployee(employee);
    adminMode_ = employee.isAdmin();
    activePhone_ = phone;
    Logger::write("За кассой: " + employee.fullName() + (adminMode_ ? " (администратор)" : ""));
}

void Cafe::addCategory(const std::string& name) {
    requireAdmin();
    Category category(name, pickRandomColorIndex());
    if (category.name() == COMBO_CATEGORY)
        throw RuleViolationError("Категория «Комбо» создаётся автоматически при добавлении комбо-наборов");
    if (categories_.findIf([&category](const Category& c) { return c.name() == category.name(); }))
        throw DuplicateError("Категория «" + category.name() + "» уже есть");
    categories_.add(category);
    Logger::write("Добавлена категория «" + category.name() + "»");
}

void Cafe::removeCategory(const std::string& name) {
    requireAdmin();
    if (name == COMBO_CATEGORY && !combos_.empty())
        throw RuleViolationError("Нельзя удалить категорию «Комбо», пока есть сохранённые комбо-наборы");
    int index = categories_.indexIf([&name](const Category& c) { return c.name() == name; });
    if (index < 0) throw NotFoundError("Категория «" + name + "» не найдена");
    categories_.removeAt(static_cast<std::size_t>(index));
    Logger::write("Удалена категория «" + name + "»");
}

void Cafe::addDish(const std::string& categoryName, const Dish& dish) {
    requireAdmin();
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

void Cafe::removeDish(const std::string& dishName) {
    requireAdmin();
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

void Cafe::editDish(const std::string& oldName, const std::string& newName, double price,
    const std::vector<std::string>& ingredients, int amount, const std::string& unit,
    bool madeToOrder) {
    requireAdmin();
    Dish& dish = getDish(oldName);
    Dish updated(newName, price, ingredients, dish.portions(), amount, unit, madeToOrder);
    updated.setStopped(dish.isStopped());
    if (updated.name() != oldName && findDish(updated.name()) != nullptr)
        throw DuplicateError("Блюдо «" + updated.name() + "» уже есть в меню");
    dish = updated;
    if (dish.name() != oldName) {
        for (auto& combo : combos_.all())
            combo.renameDish(oldName, dish.name());
        for (auto& order : openOrders_.all())
            order.renameDish(oldName, dish.name());
        Logger::write("Изменено блюдо «" + oldName + "» -> «" + dish.name() + "»");
    }
    else {
        Logger::write("Изменено блюдо «" + dish.name() + "»");
    }
}

void Cafe::changeDishPortions(const std::string& dishName, int delta) {
    Dish& dish = getDish(dishName);
    if (dish.isMadeToOrder())
        throw RuleViolationError("Блюдо «" + dishName + "» готовится под заказ, остаток для него не ведётся");
    if (dish.portions() + delta < 0)
        throw RuleViolationError("Остаток не может быть меньше нуля");
    dish.setPortions(dish.portions() + delta);
}

void Cafe::setDishStopped(const std::string& dishName, bool stopped) {
    getDish(dishName).setStopped(stopped);
    Logger::write(std::string("Блюдо «") + dishName + (stopped ? "» в стоп-листе" : "» убрано из стоп-листа"));
}

void Cafe::addCombo(const Combo& combo) {
    requireAdmin();
    if (findCombo(combo.name()) != nullptr)
        throw DuplicateError("Комбо «" + combo.name() + "» уже существует");
    validateComboDishes(combo);
    ensureComboCategory();
    combos_.add(combo);
    Logger::write("Создано комбо «" + combo.name() + "» (" + combo.dishesText() +
        ", скидка " + std::to_string(combo.discountPercent()) + "%)");
}

void Cafe::editCombo(const std::string& oldName, const Combo& updated) {
    requireAdmin();
    Combo& existing = getCombo(oldName);
    if (updated.name() != oldName && findCombo(updated.name()) != nullptr)
        throw DuplicateError("Комбо «" + updated.name() + "» уже существует");
    validateComboDishes(updated);
    existing = updated;
    Logger::write(updated.name() != oldName
        ? "Изменено комбо «" + oldName + "» -> «" + updated.name() + "»"
        : "Изменено комбо «" + updated.name() + "»");
}

void Cafe::removeCombo(const std::string& name) {
    requireAdmin();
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

void Cafe::addEmployee(const std::string& surname, const std::string& name, const std::string& phone) {
    requireAdmin();
    auto newcomer = std::make_shared<Employee>(surname, name, phone);
    if (staff_.findIf([&newcomer](const EmployeePtr& e) { return *e == *newcomer; }))
        throw DuplicateError("Сотрудник с таким телефоном уже есть");
    staff_.add(newcomer);
    Logger::write("Добавлен сотрудник " + newcomer->fullName());
}

void Cafe::editEmployee(const std::string& phone, const std::string& surname, const std::string& name) {
    requireAdmin();
    Employee& employee = getEmployee(phone);
    employee.setName(surname, name);
    if (current_.employeePhone() == phone) current_.setEmployee(employee);
    Logger::write("Изменён сотрудник " + employee.fullName());
}

void Cafe::removeEmployee(const std::string& phone) {
    requireAdmin();
    const Employee& employee = getEmployee(phone);
    if (employee.isAdmin())
        throw RuleViolationError("Администратора удалить нельзя");
    if (history_.findIf([&phone](const Order& o) { return o.employeePhone() == phone; }) ||
        openOrders_.findIf([&phone](const Order& o) { return o.employeePhone() == phone; }))
        throw RuleViolationError("У сотрудника " + employee.fullName() +
            " есть заказы (открытые или оплаченные), удалять его нельзя");
    int index = staff_.indexIf([&phone](const EmployeePtr& e) { return e->phone() == phone; });
    if (index < 0) throw NotFoundError("Сотрудник не найден");
    std::string fullName = employee.fullName();
    staff_.removeAt(static_cast<std::size_t>(index));
    Logger::write("Удалён сотрудник " + fullName);
}

void Cafe::addTable(const std::string& name) {
    requireAdmin();
    Table table(name);
    if (tables_.findIf([&table](const Table& t) { return t == table; }))
        throw DuplicateError("Стол «" + table.name() + "» уже есть");
    tables_.add(table);
    Logger::write("Добавлен стол «" + table.name() + "»");
}

void Cafe::renameTable(const std::string& oldName, const std::string& newName) {
    requireAdmin();
    Table& table = getTable(oldName);
    Table renamed(newName);
    if (renamed.name() != oldName && tables_.findIf([&renamed](const Table& t) { return t == renamed; }))
        throw DuplicateError("Стол «" + renamed.name() + "» уже есть");
    table.rename(newName);
    Order* open = openOrders_.findIf([&table](const Order& o) { return o.number() == table.orderNumber(); });
    if (table.status() == TableStatus::Unpaid && open != nullptr) open->setTable(table.name());
    Logger::write("Стол «" + oldName + "» переименован в «" + table.name() + "»");
}

void Cafe::removeTable(const std::string& name) {
    requireAdmin();
    Table& table = getTable(name);
    if (!table.isFree())
        throw RuleViolationError("Стол «" + name + "» сейчас " + table.statusText() + ", удалять его нельзя");
    int index = tables_.indexIf([&table](const Table& t) { return t == table; });
    if (index < 0) throw NotFoundError("Стол не найден");
    tables_.removeAt(static_cast<std::size_t>(index));
    Logger::write("Удалён стол «" + name + "»");
}

void Cafe::addCustomer(const std::string& surname, const std::string& name, const std::string& phone) {
    Customer newcomer(surname, name, phone);
    if (customers_.findIf([&newcomer](const Customer& c) { return c == newcomer; }))
        throw DuplicateError("Клиент с таким телефоном уже есть");
    customers_.add(newcomer);
    Logger::write("Добавлен клиент " + newcomer.fullName());
}

void Cafe::editCustomer(const std::string& oldPhone, const std::string& surname,
    const std::string& name, const std::string& newPhone) {
    Customer& customer = getCustomer(oldPhone);
    Customer updated(surname, name, newPhone, customer.totalSpent());
    if (updated.phone() != oldPhone &&
        customers_.findIf([&updated](const Customer& c) { return c == updated; }))
        throw DuplicateError("Клиент с таким телефоном уже есть");
    customer = updated;
    if (current_.customerPhone() == oldPhone) current_.setCustomer(customer);
    Logger::write("Изменён клиент " + customer.fullName());
}

void Cafe::removeCustomer(const std::string& phone) {
    int index = customers_.indexIf([&phone](const Customer& c) { return c.phone() == phone; });
    if (index < 0) throw NotFoundError("Клиент с телефоном " + phone + " не найден");
    if (current_.customerPhone() == phone) current_.clearCustomer();
    std::string fullName = customers_.at(static_cast<std::size_t>(index)).fullName();
    customers_.removeAt(static_cast<std::size_t>(index));
    Logger::write("Удалён клиент " + fullName);
}

void Cafe::setOrderCustomer(const std::string& customerPhone) {
    current_.setCustomer(getCustomer(customerPhone));
}

void Cafe::clearOrderCustomer() {
    current_.clearCustomer();
}

void Cafe::setOrderComment(const std::string& comment) {
    current_.setComment(comment);
}

void Cafe::addToOrder(const std::string& dishName, int qty) {
    requireDraft();
    current_.addDish(getDish(dishName), qty);
}

void Cafe::removeFromOrder(const std::string& dishName, int qty) {
    requireDraft();
    Dish* dish = findDishPtr(dishName);
    if (dish != nullptr) current_.removeDish(*dish, qty);
    else current_.removeLine(dishName, qty);
}

void Cafe::addComboToOrder(const std::string& comboName, int qty) {
    requireDraft();
    const Combo& combo = getCombo(comboName);
    std::vector<Dish*> dishes;
    dishes.reserve(combo.dishNames().size());
    for (const std::string& dishName : combo.dishNames()) {
        dishes.push_back(&getDish(dishName));
    }
    current_.addCombo(combo.name(), dishes, combo.discountPercent(), qty);
}

void Cafe::removeComboFromOrder(const std::string& comboName, int qty) {
    requireDraft();
    auto removed = current_.removeCombo(comboName, qty);
    for (const auto& item : removed) {
        Dish* dish = findDishPtr(item.first);
        if (dish != nullptr) dish->giveBack(item.second);
    }
}

void Cafe::clearCurrentOrder() {
    requireDraft();
    std::vector<OrderLine> lines = current_.lines();
    for (const auto& line : lines) {
        if (line.isFromCombo()) {
            int comboQty = current_.comboQuantity(line.comboName());
            if (comboQty > 0) removeComboFromOrder(line.comboName(), comboQty);
        }
        else {
            removeFromOrder(line.dishName(), line.quantity());
        }
    }
    current_.clearCustomer();
    current_.setComment("");
}

void Cafe::startOrder(const std::string& tableName) {
    if (activePhone_.empty()) throw RuleViolationError("Сначала выберите сотрудника");
    if (draftActive_) throw RuleViolationError("Оформление заказа уже открыто");
    if (!tableName.empty()) {
        Table& table = getTable(tableName);
        if (!table.isFree())
            throw RuleViolationError("Стол «" + tableName + "» сейчас " + table.statusText());
    }
    resetDraft(tableName);
    draftActive_ = true;
}

void Cafe::editOrder(const std::string& tableName) {
    if (activePhone_.empty()) throw RuleViolationError("Сначала выберите сотрудника");
    if (draftActive_) throw RuleViolationError("Оформление заказа уже открыто");
    Table& table = getTable(tableName);
    if (table.status() != TableStatus::Unpaid)
        throw RuleViolationError("Править можно только неоплаченный заказ. Стол «" + tableName +
            "» сейчас " + table.statusText());
    const Order* open = openOrders_.findIf([&table](const Order& o) { return o.number() == table.orderNumber(); });
    if (open == nullptr) throw NotFoundError("Открытый заказ стола «" + tableName + "» не найден");
    current_ = *open;
    draftActive_ = true;
}

const Order* Cafe::editedOrder() const {
    if (!draftActive_) return nullptr;
    return openOrders_.findIf([this](const Order& o) { return o.number() == current_.number(); });
}

bool Cafe::draftChanged() const {
    const Order* original = editedOrder();
    if (original == nullptr) return !current_.lines().empty();
    if (original->lines().size() != current_.lines().size() ||
        original->customerPhone() != current_.customerPhone() ||
        original->comment() != current_.comment())
        return true;
    for (std::size_t i = 0; i < original->lines().size(); ++i) {
        if (original->lines()[i].dishName() != current_.lines()[i].dishName() ||
            original->lines()[i].comboName() != current_.lines()[i].comboName() ||
            original->lines()[i].quantity() != current_.lines()[i].quantity())
            return true;
    }
    return false;
}

void Cafe::cancelOrder() {
    requireDraft();
    std::map<std::string, int, std::less<>> toReturn;
    for (const auto& line : current_.lines()) toReturn[line.dishName()] += line.quantity();
    const Order* original = editedOrder();
    if (original != nullptr)
        for (const auto& line : original->lines()) toReturn[line.dishName()] -= line.quantity();
    for (const auto& [dishName, delta] : toReturn) {
        Dish* dish = findDishPtr(dishName);
        if (dish == nullptr || dish->isMadeToOrder()) continue;
        if (delta > 0) dish->giveBack(delta);
        if (delta < 0) dish->setPortions(std::max(0, dish->portions() + delta));
    }
    draftActive_ = false;
    resetDraft("");
}

void Cafe::sendPrecheck() {
    requireDraft();
    if (current_.tableName().empty())
        throw RuleViolationError("Пречек оформляется только для заказа на стол");
    current_.canPay();
    Table& table = getTable(current_.tableName());
    Order* stored = openOrders_.findIf([this](const Order& o) { return o.number() == current_.number(); });
    if (stored != nullptr) {
        if (table.status() != TableStatus::Unpaid || table.orderNumber() != current_.number())
            throw RuleViolationError("Стол «" + table.name() + "» больше не связан с этим заказом");
        *stored = current_;
        Logger::write("Изменён заказ №" + std::to_string(current_.number()) + ", " + table.name());
    }
    else {
        current_.stampTime();
        table.take(current_.number(), false);
        openOrders_.add(current_);
        Logger::write("Пречек: заказ №" + std::to_string(current_.number()) + ", " + table.name());
        ++nextNumber_;
    }
    draftActive_ = false;
    resetDraft("");
}

void Cafe::registerPayment(const Order& paidOrder) {
    Employee& employee = getEmployee(paidOrder.employeePhone());
    employee.addReceipt(paidOrder.number(), paidOrder.total());
    if (!paidOrder.customerPhone().empty()) {
        Customer* customer = customers_.findIf(
            [&paidOrder](const Customer& c) { return c.phone() == paidOrder.customerPhone(); });
        if (customer != nullptr) customer->addPurchase(paidOrder.total());
    }
    history_.add(paidOrder);
    Logger::write("Оплачен заказ №" + std::to_string(paidOrder.number()) + " на сумму " +
        formatMoney(paidOrder.total()));
}

int Cafe::payCurrentOrder() {
    requireDraft();
    current_.canPay();
    getEmployee(current_.employeePhone());
    bool editing = isEditingOrder();
    Table* table = nullptr;
    if (!current_.tableName().empty()) {
        table = &getTable(current_.tableName());
        if (editing) {
            if (table->status() != TableStatus::Unpaid || table->orderNumber() != current_.number())
                throw RuleViolationError("Стол «" + table->name() + "» больше не связан с этим заказом");
        }
        else if (!table->isFree()) {
            throw RuleViolationError("Стол «" + table->name() + "» сейчас " + table->statusText());
        }
    }

    current_.pay();
    int number = current_.number();
    if (table != nullptr) {
        if (editing) table->pay();
        else table->take(number, true);
    }
    registerPayment(current_);
    if (editing) {
        int index = openOrders_.indexIf([number](const Order& o) { return o.number() == number; });
        if (index >= 0) openOrders_.removeAt(static_cast<std::size_t>(index));
    }
    else {
        ++nextNumber_;
    }
    draftActive_ = false;
    resetDraft("");
    return number;
}

void Cafe::payTable(const std::string& tableName) {
    if (draftActive_) throw RuleViolationError("Сначала закройте оформление заказа");
    Table& table = getTable(tableName);
    if (table.status() != TableStatus::Unpaid)
        throw RuleViolationError("За столом «" + tableName + "» нет неоплаченного счёта");
    int index = openOrders_.indexIf([&table](const Order& o) { return o.number() == table.orderNumber(); });
    if (index < 0) throw NotFoundError("Открытый заказ стола «" + tableName + "» не найден");
    Order order = openOrders_.at(static_cast<std::size_t>(index));
    order.pay();
    registerPayment(order);
    openOrders_.removeAt(static_cast<std::size_t>(index));
    table.pay();
}

void Cafe::releaseTable(const std::string& tableName) {
    if (draftActive_) throw RuleViolationError("Сначала закройте оформление заказа");
    getTable(tableName).release();
    Logger::write("Освобождён стол «" + tableName + "»");
}

void Cafe::moveTable(const std::string& from, const std::string& to) {
    if (draftActive_) throw RuleViolationError("Сначала закройте оформление заказа");
    if (from == to) throw ValidationError("Выберите другой стол");
    Table& source = getTable(from);
    Table& target = getTable(to);
    if (source.isFree()) throw RuleViolationError("Стол «" + from + "» свободен, переносить нечего");
    if (!target.isFree())
        throw RuleViolationError("Стол «" + to + "» не свободен (" + target.statusText() + ")");
    if (source.status() == TableStatus::Unpaid) {
        Order* open = openOrders_.findIf([&source](const Order& o) { return o.number() == source.orderNumber(); });
        if (open != nullptr) open->setTable(to);
    }
    target.restore(source.status(), source.orderNumber());
    source.restore(TableStatus::Free, 0);
    Logger::write("Перенос: «" + from + "» -> «" + to + "»");
}

SalesAnalysis Cafe::analyzeSales(int minReceipts) const {
    SalesAnalysis result;
    const auto& orders = history_.all();
    result.analyzedReceipts = static_cast<int>(orders.size());
    if (orders.empty()) return result;

    std::map<std::string, int, std::less<>> portionsByDish;
    std::map<std::string, int, std::less<>> receiptsByDish;
    std::map<std::vector<std::string>, int> comboCounts;

    for (const Order& order : orders) {
        std::set<std::string, std::less<>> uniqueDishes;
        for (const OrderLine& line : order.lines()) {
            portionsByDish[line.dishName()] += line.quantity();
            uniqueDishes.insert(line.dishName());
        }
        for (const std::string& dishName : uniqueDishes) {
            ++receiptsByDish[dishName];
        }
        std::vector<std::string> sorted(uniqueDishes.begin(), uniqueDishes.end());
        addOrderCombinations(sorted, comboCounts);
    }

    result.participatingDishes = static_cast<int>(receiptsByDish.size());
    result.dishPopularity = buildDishPopularity(portionsByDish, receiptsByDish);

    for (const auto& entry : comboCounts) {
        if (entry.second < minReceipts) continue;
        result.suggestions.push_back(buildSuggestion(entry.first, entry.second, receiptsByDish));
    }

    std::sort(result.suggestions.begin(), result.suggestions.end(),
        [](const ComboSuggestion& a, const ComboSuggestion& b) {
            if (a.coPurchaseCount != b.coPurchaseCount) return a.coPurchaseCount > b.coPurchaseCount;
            if (std::abs(a.averageFrequency - b.averageFrequency) > 0.01)
                return a.averageFrequency > b.averageFrequency;
            if (a.dishNames.size() != b.dishNames.size())
                return a.dishNames.size() < b.dishNames.size();
            return a.dishNames < b.dishNames;
        });

    result.foundCombinations = static_cast<int>(result.suggestions.size());
    return result;
}

std::vector<const Person*> Cafe::allPeople() const {
    std::vector<const Person*> people;
    for (const auto& employee : staff_.all()) people.push_back(employee.get());
    for (const auto& customer : customers_.all()) people.push_back(&customer);
    return people;
}

std::set<std::string, std::less<>> Cafe::allIngredients() const {
    std::set<std::string, std::less<>> result;
    for (const auto& category : categories_.all())
        for (const auto& dish : category.dishes())
            result.insert(dish.ingredients().begin(), dish.ingredients().end());
    return result;
}

std::vector<const Dish*> Cafe::findDishesByIngredient(const std::string& ingredient) const {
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

ShiftReport Cafe::makeReport() const {
    const std::vector<Order>& orders = history_.all();
    ShiftReport report;

    report.revenue = sumBy(orders, [](const Order& o) { return o.total(); });
    report.discountSum = sumBy(orders, [](const Order& o) { return o.discountAmount(); });
    report.receiptCount = static_cast<int>(orders.size());
    report.openOrders = static_cast<int>(openOrders_.size());

    if (!orders.empty()) {
        report.averageCheck = report.revenue / report.receiptCount;
        report.maxCheck = std::max_element(orders.begin(), orders.end())->total();
        report.minCheck = std::min_element(orders.begin(), orders.end())->total();
    }

    for (const auto& employee : staff_.all()) {
        auto isHis = [&employee](const Order& o) { return o.employeePhone() == employee->phone(); };
        EmployeeStat stat;
        stat.name = employee->fullName();
        stat.receipts = countIf(orders, isHis);
        stat.revenue = sumBy(orders, [](const Order& o) { return o.total(); }, isHis);
        report.employees.push_back(stat);
    }

    std::map<std::string, int, std::less<>> sold;
    for (const auto& order : orders)
        for (const auto& line : order.lines())
            sold[line.dishName()] += line.quantity();
    report.topDishes.assign(sold.begin(), sold.end());
    std::sort(report.topDishes.begin(), report.topDishes.end(),
        [](const std::pair<std::string, int>& a, const std::pair<std::string, int>& b) {
            if (a.second != b.second) return a.second > b.second;
            return a.first < b.first;
        });
    if (report.topDishes.size() > 5) report.topDishes.resize(5);

    std::for_each(customers_.all().begin(), customers_.all().end(),
        [&report](const Customer& c) { ++report.customersByDiscount[c.discountPercent()]; });

    for (const auto& category : categories_.all())
        report.stoppedDishes += static_cast<int>(std::count_if(
            category.dishes().begin(), category.dishes().end(),
            [](const Dish& d) { return d.isStopped(); }));
    report.ingredientCount = static_cast<int>(allIngredients().size());
    return report;
}