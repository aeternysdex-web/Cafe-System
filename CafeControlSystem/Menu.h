#pragma once
#include <istream>
#include <ostream>
#include <string>
#include <vector>

class Dish {
public:
    Dish(const std::string& name, double price, const std::vector<std::string>& ingredients,
        int portions, int amount = 0, const std::string& unit = "г", bool madeToOrder = false);

    const std::string& name() const { return name_; }
    double price() const { return price_; }
    const std::vector<std::string>& ingredients() const { return ingredients_; }
    int portions() const { return portions_; }
    bool isStopped() const { return stopped_; }
    int amount() const { return amount_; }
    const std::string& unit() const { return unit_; }
    bool isMadeToOrder() const { return madeToOrder_; }
    std::string amountText() const;
    std::string ingredientsText() const;

    void check(int qty) const;
    void take(int qty);
    void giveBack(int qty);

    void setPrice(double price);
    void setPortions(int portions);
    void setStopped(bool stopped) { stopped_ = stopped; }
    void setIngredients(const std::vector<std::string>& ingredients);
    void setAmount(int amount, const std::string& unit);
    void setMadeToOrder(bool madeToOrder) { madeToOrder_ = madeToOrder; }

    std::string toRecord() const;

    friend bool operator==(const Dish& a, const Dish& b) { return a.name_ == b.name_; }
    friend bool operator<(const Dish& a, const Dish& b) { return a.price_ < b.price_; }
    friend std::ostream& operator<<(std::ostream& out, const Dish& dish) {
        dish.writeTo(out);
        return out;
    }
    friend std::istream& operator>>(std::istream& in, Dish& dish) {
        dish.readFrom(in);
        return in;
    }

private:
    void writeTo(std::ostream& out) const;
    void readFrom(std::istream& in);

    std::string name_;
    double price_;
    std::vector<std::string> ingredients_;
    int portions_;
    bool stopped_ = false;
    int amount_;
    std::string unit_;
    bool madeToOrder_;
};

class Category {
public:
    explicit Category(const std::string& name, int colorIndex = -1);

    const std::string& name() const { return name_; }
    int colorIndex() const { return colorIndex_; }
    void setColorIndex(int colorIndex);
    const std::vector<Dish>& dishes() const { return dishes_; }

    Dish* findDish(const std::string& dishName);
    const Dish* findDish(const std::string& dishName) const;
    void addDish(const Dish& dish) { dishes_.push_back(dish); }
    bool removeDish(const std::string& dishName);

private:
    std::string name_;
    int colorIndex_;
    std::vector<Dish> dishes_;
};