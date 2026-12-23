#include <iostream>
#include "Exceptions.h"
#include "Menu.h"
#include "Person.h"
#include "Repository.h"
#include "Table.h"

int main() {
    Repository<int> numbers;
    numbers.add(10);
    numbers.add(25);
    std::cout << "Сумма чисел: " << sumBy(numbers.all(), [](int x) { return x; }) << "\n";

    Repository<Customer> customers;
    customers.add(Customer("Ким", "Мария", "+375293333333", 480.0));
    customers.add(Customer("Голякевич", "Катя", "+375333638022", 1100.0));

    customers.print(std::cout, [](const Customer& c) { return c.describe(); });

    int vipCount = countIf(customers.all(), [](const Customer& c) { return c.discountPercent() == 10; });
    std::cout << "Клиентов со скидкой 10%: " << vipCount << "\n";

    try {
        customers.at(10);
    }
    catch (const IndexError& e) {
        std::cout << "Поймана IndexError: " << e.what() << "\n";
    }
    catch (const CafeError& e) {
        std::cout << "Поймана CafeError: " << e.what() << "\n";
    }

    try {
        Dish d("Чай", -5.0, {}, 1);
    }
    catch (const ValidationError& e) {
        std::cout << "Поймана ValidationError: " << e.what() << "\n";
    }

    try {
        Table t("Стол 1");
        t.release();
    }
    catch (const RuleViolationError& e) {
        std::cout << "Поймана RuleViolationError: " << e.what() << "\n";
    }

    return 0;
}