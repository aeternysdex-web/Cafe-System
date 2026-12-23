#include <iostream>
#include <sstream>
#include "Exceptions.h"
#include "Menu.h"
#include "Order.h"
#include "Person.h"

int main() {
    Dish coffee("Капучино", 4.00, { "эспрессо", "молоко" }, 0, 250, "мл", true);
    Dish cake("Чизкейк", 7.00, { "сливочный сыр", "печенье" }, 3, 130, "г");

    std::istringstream input("Борщ;9.50;4;0;300;г;0;свёкла,капуста,мясо");
    Dish borscht("x", 0, {}, 0);
    input >> borscht;
    std::cout << "Прочитано из строки: " << borscht << "\n";
    std::cout << "Кофе дешевле торта: " << (coffee < cake ? "да" : "нет") << "\n\n";

    Employee ivan("Петров", "Иван", "+375291111111");
    Customer maria("Ким", "Мария", "+375293333333", 480.0);

    Order order(1);
    order.setTable("Стол 1");
    order.setEmployee(ivan);
    order.setCustomer(maria);
    order += coffee;
    order += cake;
    order += cake;
    order -= cake;
    order.setComment("без сахара");
    order.pay();

    std::cout << order << "\n";

    try {
        order += coffee;
    }
    catch (const RuleViolationError& e) {
        std::cout << "Защита оплаченного чека сработала: " << e.what() << "\n";
    }

    return 0;
}