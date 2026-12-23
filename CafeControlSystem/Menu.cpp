#include "Menu.h"
#include "Exceptions.h"
#include "Utils.h"
#include <cstddef>

static std::vector<std::string> cleanIngredients(const std::vector<std::string>& list) {
    std::vector<std::string> result;
    for (const auto& item : list) {
        std::string text = trim(item);
        if (text.empty()) continue;
        if (hasBadChars(text) || text.find(',') != std::string::npos)
            throw ValidationError("Ингредиент «" + text + "» содержит запрещённые символы ( | ; , )");
        result.push_back(text);
    }
    return result;
}

static void checkAmount(int amount, const std::string& unit) {
    if (amount < 0) throw ValidationError("Вес (объём) не может быть отрицательным");
    if (unit != "г" && unit != "мл") throw ValidationError("Единица измерения: «г» или «мл»");
}

Dish::Dish(const std::string& name, double price, const std::vector<std::string>& ingredients,
    int portions, int amount, const std::string& unit, bool madeToOrder)
    : name_(trim(name)), price_(price), portions_(portions), stopped_(false),
    amount_(amount), unit_(unit), madeToOrder_(madeToOrder) {
    checkText(name, "Название блюда");
    if (price < 0) throw ValidationError("Цена не может быть отрицательной");
    if (portions < 0) throw ValidationError("Остаток не может быть отрицательным");
    checkAmount(amount, unit);
    ingredients_ = cleanIngredients(ingredients);
}

std::string Dish::amountText() const {
    if (amount_ == 0) return "";
    return std::to_string(amount_) + " " + unit_;
}

void Dish::setAmount(int amount, const std::string& unit) {
    checkAmount(amount, unit);
    amount_ = amount;
    unit_ = unit;
}

std::string Dish::ingredientsText() const {
    std::string text;
    for (std::size_t i = 0; i < ingredients_.size(); ++i) {
        if (i > 0) text += ", ";
        text += ingredients_[i];
    }
    return text;
}

void Dish::check(int qty) const {
    if (qty <= 0)
        throw ValidationError("Количество должно быть больше нуля");
    if (stopped_)
        throw RuleViolationError("Блюдо «" + name_ + "» в стоп-листе");
    if (madeToOrder_) return;
    if (portions_ == 0)
        throw RuleViolationError("Блюдо «" + name_ + "» закончилось");
    if (qty > portions_)
        throw RuleViolationError("Недостаточно порций «" + name_ + "»: осталось " +
            std::to_string(portions_));
}

void Dish::take(int qty) {
    check(qty);
    if (!madeToOrder_) portions_ -= qty;
}

void Dish::giveBack(int qty) {
    if (!madeToOrder_ && qty > 0) portions_ += qty;
}

void Dish::setPrice(double price) {
    if (price < 0) throw ValidationError("Цена не может быть отрицательной");
    price_ = price;
}

void Dish::setPortions(int portions) {
    if (portions < 0) throw ValidationError("Остаток не может быть отрицательным");
    portions_ = portions;
}

void Dish::setIngredients(const std::vector<std::string>& ingredients) {
    ingredients_ = cleanIngredients(ingredients);
}

std::string Dish::toRecord() const {
    std::string text = name_ + ";" + formatMoney(price_) + ";" + std::to_string(portions_) +
        ";" + (stopped_ ? "1" : "0") + ";" + std::to_string(amount_) + ";" + unit_ +
        ";" + (madeToOrder_ ? "1" : "0") + ";";
    for (std::size_t i = 0; i < ingredients_.size(); ++i) {
        if (i > 0) text += ",";
        text += ingredients_[i];
    }
    return text;
}

std::ostream& operator<<(std::ostream& out, const Dish& dish) {
    out << dish.name_;
    if (dish.amount_ > 0) out << " " << dish.amountText();
    out << " - " << formatMoney(dish.price_);
    if (dish.madeToOrder_) out << " (готовится под заказ";
    else out << " (осталось " << dish.portions_;
    out << (dish.stopped_ ? ", в стоп-листе)" : ")");
    return out;
}

std::istream& operator>>(std::istream& in, Dish& dish) {
    std::string line;
    if (!std::getline(in, line)) return in;
    std::vector<std::string> parts = split(trim(line), ';');
    if (parts.size() != 8)
        throw ValidationError("Блюдо должно быть записано так: название;цена;остаток;стоп(0/1);вес;единица;под заказ(0/1);ингредиенты через запятую");
    double price = parseDouble(parts[1], "Цена");
    int portions = parseInt(parts[2], "Остаток");
    int amount = parseInt(parts[4], "Вес");
    if ((parts[3] != "0" && parts[3] != "1") || (parts[6] != "0" && parts[6] != "1"))
        throw ValidationError("Признаки «стоп-лист» и «под заказ» должны быть 0 или 1");
    Dish loaded(parts[0], price, split(parts[7], ','), portions, amount, parts[5], parts[6] == "1");
    loaded.stopped_ = (parts[3] == "1");
    dish = loaded;
    return in;
}

Category::Category(const std::string& name, int colorIndex)
    : name_(trim(name)), colorIndex_(colorIndex) {
    checkText(name, "Название категории");
    if (colorIndex < -1 || colorIndex > 9)
        throw ValidationError("Некорректный индекс цвета категории");
}

void Category::setColorIndex(int colorIndex) {
    if (colorIndex < -1 || colorIndex > 9)
        throw ValidationError("Некорректный индекс цвета категории");
    colorIndex_ = colorIndex;
}

Dish* Category::findDish(const std::string& dishName) {
    for (auto& dish : dishes_)
        if (dish.name() == dishName) return &dish;
    return nullptr;
}

const Dish* Category::findDish(const std::string& dishName) const {
    for (const auto& dish : dishes_)
        if (dish.name() == dishName) return &dish;
    return nullptr;
}

bool Category::removeDish(const std::string& dishName) {
    for (std::size_t i = 0; i < dishes_.size(); ++i) {
        if (dishes_[i].name() == dishName) {
            dishes_.erase(dishes_.begin() + static_cast<std::ptrdiff_t>(i));
            return true;
        }
    }
    return false;
}