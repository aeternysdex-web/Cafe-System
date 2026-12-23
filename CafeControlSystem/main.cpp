#include <iostream>
#include "Cafe.h"
#include "Utils.h"

int main() {
    Cafe cafe;

    try {
        cafe.addTable("Веранда");
    }
    catch (const AccessDeniedError& e) {
        std::cout << "Права проверены: " << e.what() << "\n";
    }

    cafe.selectEmployee("+375291111111"); // Петров Иван

    cafe.startOrder("Стол 1");
    cafe.addToOrder("Латте", 2);
    cafe.addToOrder("Тирамису", 1);
    cafe.sendPrecheck();
    cafe.moveTable("Стол 1", "Стол 5");
    cafe.payTable("Стол 5");
    cafe.releaseTable("Стол 5");

    cafe.startOrder("");
    cafe.setOrderCustomer("+375293333333");
    cafe.addToOrder("Цезарь", 2);
    cafe.payCurrentOrder();

    ShiftReport report = cafe.makeReport();
    std::cout << "Чеков закрыто: " << report.receiptCount
        << ", выручка: " << formatMoney(report.revenue)
        << ", средний чек: " << formatMoney(report.averageCheck) << "\n";
    std::cout << "Уникальных ингредиентов в меню (set): " << report.ingredientCount << "\n";
    std::cout << "Блюд с эспрессо: " << cafe.findDishesByIngredient("эспрессо").size() << "\n";

    for (const Person* person : cafe.allPeople()) {
        std::cout << *person << "\n";
    }

    return 0;
}