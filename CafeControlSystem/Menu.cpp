#include "Menu.h"
#include "Utils.h"
#include <cstddef>
#include <stdexcept>

Dish::Dish(const std::string& name, double price,
    const std::vector<std::string>& ingredients, int portions)
    : name_(trim(name)), price_(price), ingredients_(ingredients),
    portions_(portions), stopped_(false) {
    if (name_.empty()) throw std::invalid_argument("Название блюда не может быть пустым");
    if (price < 0) throw std::invalid_argument("Цена не может быть отрицательной");
    if (portions < 0) throw std::invalid_argument("Остаток не может быть отрицательным");
}

std::string Dish::ingredientsText() const {
    std::string text;
    for (std::size_t i = 0; i < ingredients_.size(); ++i) {
        if (i > 0) text += ", ";
        text += ingredients_[i];
    }
    return text;
}

void Dish::take(int qty) {
    if (qty <= 0) throw std::invalid_argument("Количество должно быть больше нуля");
    if (stopped_) throw std::runtime_error("Блюдо «" + name_ + "» в стоп-листе");
    if (portions_ == 0) throw std::runtime_error("Блюдо «" + name_ + "» закончилось");
    if (qty > portions_) {
        throw std::runtime_error("Недостаточно порций «" + name_ + "»: осталось " +
            std::to_string(portions_));
    }
    portions_ -= qty;
}

void Dish::giveBack(int qty) {
    if (qty > 0) portions_ += qty;
}

void Dish::setPrice(double price) {
    if (price < 0) throw std::invalid_argument("Цена не может быть отрицательной");
    price_ = price;
}

void Dish::setPortions(int portions) {
    if (portions < 0) throw std::invalid_argument("Остаток не может быть отрицательным");
    portions_ = portions;
}


Category::Category(const std::string& name) : name_(trim(name)) {
    if (name_.empty()) throw std::invalid_argument("Название категории не может быть пустым");
}

Dish* Category::findDish(const std::string& dishName) {
    for (auto& dish : dishes_) {
        if (dish.name() == dishName) return &dish;
    }
    return nullptr;
}

const Dish* Category::findDish(const std::string& dishName) const {
    for (const auto& dish : dishes_) {
        if (dish.name() == dishName) return &dish;
    }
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