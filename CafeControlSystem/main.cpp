#include <cstdio>
#include <iostream>
#include "Cafe.h"
#include "Logger.h"
#include "Storage.h"

int main() {
    Logger::setFile("test.log");

    Cafe cafe;
    cafe.selectEmployee("+375291111111");
    cafe.startOrder("Стол 1");
    cafe.addToOrder("Латте", 2);
    cafe.sendPrecheck();

    cafe.startOrder("");
    cafe.setOrderCustomer("+375293333333");
    cafe.addToOrder("Цезарь", 2);
    cafe.payCurrentOrder();

    DataStorage::save(cafe, "test_data.txt");

    Cafe loaded(false);
    DataStorage::load(loaded, "test_data.txt");
    std::cout << "Загружено закрытых заказов: " << loaded.history().size()
        << ", открытых: " << loaded.openOrders().size() << "\n";

    std::cout << "\n" << ReportWriter::buildText(loaded);

    try {
        DataStorage::load(loaded, "net_takogo_faila.txt");
    }
    catch (const FileError& e) {
        std::cout << "Ошибка файла обработана: " << e.what() << "\n";
    }

    std::remove("test_data.txt");
    std::remove("test.log");
    return 0;
}