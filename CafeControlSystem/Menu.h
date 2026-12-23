#pragma once
#include <string>
#include <vector>

class Dish {
public:
    Dish(const std::string& name, double price,
        const std::vector<std::string>& ingredients, int portions);

    const std::string& name() const { return name_; }
    double price() const { return price_; }
    const std::vector<std::string>& ingredients() const { return ingredients_; }
    int portions() const { return portions_; }
    bool isStopped() const { return stopped_; }

    std::string ingredientsText() const;

    void take(int qty);
    void giveBack(int qty);

    void setPrice(double price);
    void setPortions(int portions);
    void setStopped(bool stopped) { stopped_ = stopped; }

private:
    std::string name_;
    double price_;
    std::vector<std::string> ingredients_;
    int portions_; 
    bool stopped_;  
};

class Category {
public:
    explicit Category(const std::string& name);

    const std::string& name() const { return name_; }
    const std::vector<Dish>& dishes() const { return dishes_; }

    Dish* findDish(const std::string& dishName);
    const Dish* findDish(const std::string& dishName) const;

    void addDish(const Dish& dish) { dishes_.push_back(dish); }
    bool removeDish(const std::string& dishName); 

private:
    std::string name_;
    std::vector<Dish> dishes_; 
};