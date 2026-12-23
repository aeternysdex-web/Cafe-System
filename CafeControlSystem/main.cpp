#include <iostream>
#include "Menu.h"
#include "Table.h"
#include "Utils.h"

int main() {
    Category salads("Салаты");
    salads.addDish(Dish("Цезарь", 7.50, { "курица", "салат романо", "пармезан" }, 5));
    salads.addDish(Dish("Греческий", 6.50, { "огурец", "томат", "фета" }, 3));

    Dish* caesar = salads.findDish("Цезарь");
    if (caesar != nullptr) {
        std::cout << "Блюдо: " << caesar->name()
            << ", цена: " << formatMoney(caesar->price())
            << ", остаток: " << caesar->portions() << "\n";

        caesar->take(2); 
        std::cout << "После взятия 2 порций осталось: " << caesar->portions() << "\n";
    }

    Table table1("Стол 1");
    std::cout << table1.name() << ": " << table1.statusText() << "\n";
    table1.take(101, false);
    std::cout << table1.name() << " после пречека: " << table1.statusText() << "\n";
    table1.pay();
    std::cout << table1.name() << " после оплаты: " << table1.statusText() << "\n";
    table1.release();
    std::cout << table1.name() << " после освобождения: " << table1.statusText() << "\n";

    return 0;
}