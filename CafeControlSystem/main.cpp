#include <iostream>
#include <memory>
#include <vector>
#include "Menu.h"
#include "Person.h"
#include "Table.h"

int main() {
    std::vector<std::unique_ptr<Person>> people;
    people.push_back(std::make_unique<Employee>("Петров", "Иван", "+375291111111"));
    people.push_back(std::make_unique<Administrator>("Кузнецов", "Павел", "+375290000000", "admin123"));
    people.push_back(std::make_unique<Customer>("Ким", "Мария", "+375293333333", 520.0));

    if (auto* emp = dynamic_cast<Employee*>(people[0].get())) {
        emp->addReceipt(1, 25.50);
    }

    for (const auto& person : people) {
        std::cout << *person << " | оборот: " << person->turnover() << "\n";
    }

    Customer c1("Иванов", "Пётр", "+375291234567", 100);
    Customer c2("Другой", "Имя", "+375291234567", 0);
    std::cout << "Один и тот же человек (по телефону): " << (c1 == c2 ? "да" : "нет") << "\n";

    return 0;
}