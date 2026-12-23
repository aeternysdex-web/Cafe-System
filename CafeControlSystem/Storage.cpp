#include "Storage.h"
#include <algorithm>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include "CafeAnalytics.h"
#include "Logger.h"
#include "Utils.h"

namespace {

    struct PendingOrder {
        bool active = false;
        int number = 0;
        OrderSnapshot snapshot;

        Order buildOrder() const {
            Order order(number);
            order.restore(snapshot);
            return order;
        }
    };

    void needParts(const std::vector<std::string>& parts, std::size_t count, const std::string& tag) {
        if (parts.size() != count)
            throw ValidationError("запись " + tag + " должна содержать " + std::to_string(count) +
                " полей, а в строке их " + std::to_string(parts.size()));
    }

    void writeStaffAndCustomers(std::ostream& out, const Cafe& cafe) {
        for (const auto& employee : cafe.staff().all().all()) {
            if (employee->isAdmin()) {
                const auto* admin = dynamic_cast<const Administrator*>(employee.get());
                if (admin == nullptr) throw FileError("Некорректные данные администратора");
                out << "STAFF|A|" << admin->surname() << "|" << admin->name() << "|"
                    << admin->phone() << "|" << admin->passwordHash() << "\n";
            }
            else {
                out << "STAFF|E|" << employee->surname() << "|" << employee->name() << "|"
                    << employee->phone() << "\n";
            }
        }
        for (const auto& customer : cafe.customers().all().all()) {
            out << "CUSTOMER|" << customer.surname() << "|" << customer.name() << "|"
                << customer.phone() << "|" << formatMoney(customer.totalSpent()) << "\n";
        }
    }

    void writeMenuAndCombos(std::ostream& out, const Cafe& cafe) {
        std::map<std::string, int, std::less<>> reserved;
        for (const auto& line : cafe.orders().current().lines())
            reserved[line.dishName()] += line.quantity();
        const Order* edited = cafe.orders().editedOrder();
        if (edited != nullptr) {
            for (const auto& line : edited->lines())
                reserved[line.dishName()] -= line.quantity();
        }

        for (const auto& category : cafe.menu().categories().all()) {
            out << "CATEGORY|" << category.name() << "|" << category.colorIndex() << "\n";
            for (const auto& dish : category.dishes()) {
                Dish copy = dish;
                if (!dish.isMadeToOrder())
                    copy.setPortions(std::max(0, dish.portions() + reserved[dish.name()]));
                out << "DISH|" << category.name() << "|" << copy.toRecord() << "\n";
            }
        }

        for (const auto& combo : cafe.menu().combos().all()) {
            out << "COMBO|" << combo.name() << "|" << combo.discountPercent() << "|";
            const auto& names = combo.dishNames();
            for (std::size_t i = 0; i < names.size(); ++i) {
                if (i > 0) out << ";";
                out << names[i];
            }
            out << "\n";
        }
    }

    void writeOrderRecord(std::ostream& out, const Order& order) {
        out << "ORDER|" << order.number() << "|" << (order.isPaid() ? 1 : 0) << "|"
            << order.tableName() << "|" << order.employeeName() << "|"
            << order.employeePhone() << "|" << order.customerName() << "|"
            << order.customerPhone() << "|" << order.discountPercent() << "|"
            << order.comment() << "|" << order.dateTime() << "\n";
        for (const auto& line : order.lines()) {
            out << "LINE|" << line.dishName() << "|" << formatMoney(line.price()) << "|"
                << line.quantity() << "|" << line.comboName() << "\n";
        }
    }

    void writeTablesAndOrders(std::ostream& out, const Cafe& cafe) {
        for (const auto& table : cafe.tables().all()) {
            char code = 'F';
            if (table.status() == TableStatus::Unpaid) code = 'U';
            if (table.status() == TableStatus::Occupied) code = 'O';
            out << "TABLE|" << table.name() << "|" << code << "|" << table.orderNumber() << "\n";
        }
        for (const auto& order : cafe.orders().openOrders().all()) writeOrderRecord(out, order);
        for (const auto& order : cafe.orders().history().all()) writeOrderRecord(out, order);
    }

    void beginPendingOrder(PendingOrder& pending, const std::vector<std::string>& parts) {
        needParts(parts, 11, "ORDER");
        pending.active = true;
        pending.number = parseInt(parts[1], "Номер заказа");
        if (pending.number <= 0) throw ValidationError("номер заказа должен быть больше нуля");
        if (parts[2] != "0" && parts[2] != "1") throw ValidationError("признак оплаты должен быть 0 или 1");
        pending.snapshot.paid = (parts[2] == "1");
        pending.snapshot.tableName = parts[3];
        pending.snapshot.employeeName = parts[4];
        pending.snapshot.employeePhone = parts[5];
        pending.snapshot.customerName = parts[6];
        pending.snapshot.customerPhone = parts[7];
        pending.snapshot.discountPercent = parseInt(parts[8], "Скидка");
        pending.snapshot.comment = parts[9];
        pending.snapshot.dateTime = parts[10];
    }

    void appendPendingLine(PendingOrder& pending, const std::vector<std::string>& parts) {
        if (!pending.active) throw ValidationError("строка LINE стоит до строки ORDER");
        needParts(parts, 5, "LINE");
        double price = parseDouble(parts[2], "Цена");
        int quantity = parseInt(parts[3], "Количество");
        if (price < 0) throw ValidationError("цена в заказе не может быть отрицательной");
        if (quantity <= 0) throw ValidationError("количество в заказе должно быть больше нуля");
        pending.snapshot.lines.emplace_back(parts[1], price, quantity, parts[4]);
    }

    bool consumeHeaderIfNeeded(const std::string& line, bool& headerSeen) {
        if (headerSeen) return false;
        if (line != "CAFE_DATA")
            throw ValidationError("это не файл данных кафе (неверный заголовок)");
        headerSeen = true;
        return true;
    }

    void verifyLoadedFlags(bool badStream, bool headerSeen, bool endSeen, bool adminSeen) {
        if (badStream) throw FileError("Ошибка чтения файла");
        if (!headerSeen) throw ValidationError("Файл пуст или это не файл данных кафе");
        if (!endSeen) throw ValidationError("Файл повреждён: нет строки END (возможно, запись была прервана)");
        if (!adminSeen) throw ValidationError("В файле нет ни одного администратора");
    }

}

void DataStorage::save(const Cafe& cafe, const std::filesystem::path& path) {
    std::filesystem::path tempPath = path;
    tempPath += ".tmp";

    {
        std::ofstream out(tempPath);
        if (!out.is_open())
            throw FileError("Не удалось открыть файл для записи (нет доступа или неверный путь)");

        out << "CAFE_DATA\n";
        writeStaffAndCustomers(out, cafe);
        writeMenuAndCombos(out, cafe);
        writeTablesAndOrders(out, cafe);
        out << "END\n";
        out.flush();
        if (!out) throw FileError("Ошибка записи данных в файл");
    }

    std::error_code error;
    std::filesystem::rename(tempPath, path, error);
    if (error) throw FileError("Не удалось заменить файл данных: " + error.message());
}

void DataStorage::loadStaff(Cafe& loaded, const std::vector<std::string>& parts, bool& adminSeen) {
    if (parts.size() < 2) throw ValidationError("запись STAFF слишком короткая");
    EmployeePtr employee;
    if (parts[1] == "A") {
        needParts(parts, 6, "STAFF|A");
        bool alreadyHashed = (parts[5].size() == 64 &&
            std::all_of(parts[5].begin(), parts[5].end(), [](char c) {
                return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
                }));
        employee = std::make_shared<Administrator>(parts[2], parts[3], parts[4], parts[5], alreadyHashed);
        adminSeen = true;
    }
    else if (parts[1] == "E") {
        needParts(parts, 5, "STAFF|E");
        employee = std::make_shared<Employee>(parts[2], parts[3], parts[4]);
    }
    else {
        throw ValidationError("неизвестный тип сотрудника «" + parts[1] + "»");
    }
    if (loaded.staff_.staff_.findIf([&employee](const EmployeePtr& e) { return *e == *employee; }))
        throw DuplicateError("сотрудник с телефоном " + employee->phone() + " встречается дважды");
    loaded.staff_.staff_.add(employee);
}

void DataStorage::loadCustomer(Cafe& loaded, const std::vector<std::string>& parts) {
    needParts(parts, 5, "CUSTOMER");
    Customer customer(parts[1], parts[2], parts[3], parseDouble(parts[4], "Накоплено"));
    if (loaded.customers_.customers_.findIf([&customer](const Customer& c) { return c == customer; }))
        throw DuplicateError("клиент с телефоном " + customer.phone() + " встречается дважды");
    loaded.customers_.customers_.add(customer);
}

void DataStorage::loadCategory(Cafe& loaded, const std::vector<std::string>& parts) {
    if (parts.size() != 2 && parts.size() != 3)
        throw ValidationError("запись CATEGORY должна содержать 2 или 3 поля");
    int colorIndex = (parts.size() == 3) ? parseInt(parts[2], "Цвет категории") : -1;
    if (colorIndex == -1) colorIndex = loaded.menu_.pickRandomColorIndex();
    if (colorIndex < 0 || colorIndex > 9)
        throw ValidationError("индекс цвета категории должен быть от 0 до 9");
    Category category(parts[1], colorIndex);
    if (loaded.menu_.categories_.findIf([&category](const Category& c) { return c.name() == category.name(); }))
        throw DuplicateError("категория «" + category.name() + "» встречается дважды");
    loaded.menu_.categories_.add(category);
}

void DataStorage::loadDish(Cafe& loaded, const std::vector<std::string>& parts) {
    needParts(parts, 3, "DISH");
    const std::string& categoryName = parts[1];
    Category* category = loaded.menu_.categories_.findIf(
        [&categoryName](const Category& c) { return c.name() == categoryName; });
    if (category == nullptr)
        throw NotFoundError("категория «" + categoryName + "» для блюда не найдена");
    Dish dish("x", 0, {}, 0);
    std::istringstream record(parts[2]);
    record >> dish;
    if (loaded.menu_.findDish(dish.name()) != nullptr)
        throw DuplicateError("блюдо «" + dish.name() + "» встречается дважды");
    category->addDish(dish);
}

void DataStorage::loadCombo(Cafe& loaded, const std::vector<std::string>& parts) {
    needParts(parts, 4, "COMBO");
    int discount = parseInt(parts[2], "Скидка комбо");
    Combo combo(parts[1], split(parts[3], ';'), discount);
    if (loaded.menu_.findCombo(combo.name()) != nullptr)
        throw DuplicateError("комбо «" + combo.name() + "» встречается дважды");
    loaded.menu_.validateComboDishes(combo);
    loaded.menu_.ensureComboCategory();
    loaded.menu_.combos_.add(combo);
}

void DataStorage::loadTable(Cafe& loaded, const std::vector<std::string>& parts) {
    needParts(parts, 4, "TABLE");
    Table table(parts[1]);
    if (parts[2] != "F" && parts[2] != "U" && parts[2] != "O")
        throw ValidationError("состояние стола должно быть F, U или O");
    TableStatus status = TableStatus::Free;
    if (parts[2] == "U") status = TableStatus::Unpaid;
    if (parts[2] == "O") status = TableStatus::Occupied;
    table.restore(status, parseInt(parts[3], "Номер заказа стола"));
    if (loaded.tables_.findIf([&table](const Table& t) { return t == table; }))
        throw DuplicateError("стол «" + table.name() + "» встречается дважды");
    loaded.tables_.add(table);
}

bool DataStorage::loadEntityRecord(Cafe& loaded, const std::vector<std::string>& parts, bool& adminSeen) {
    const std::string& tag = parts[0];
    if (tag == "STAFF") loadStaff(loaded, parts, adminSeen);
    else if (tag == "CUSTOMER") loadCustomer(loaded, parts);
    else if (tag == "CATEGORY") loadCategory(loaded, parts);
    else if (tag == "DISH") loadDish(loaded, parts);
    else if (tag == "COMBO") loadCombo(loaded, parts);
    else if (tag == "TABLE") loadTable(loaded, parts);
    else return false;
    return true;
}

void DataStorage::storeOrder(Cafe& loaded, const Order& order) {
    if (order.lines().empty())
        throw ValidationError("в заказе №" + std::to_string(order.number()) + " нет блюд");
    if (!loaded.staff_.staff_.findIf([&order](const EmployeePtr& e) { return e->phone() == order.employeePhone(); }))
        throw NotFoundError("в заказе №" + std::to_string(order.number()) +
            " указан несуществующий сотрудник " + order.employeePhone());
    auto sameNumber = [&order](const Order& o) { return o.number() == order.number(); };
    if (loaded.orders_.history_.findIf(sameNumber) || loaded.orders_.openOrders_.findIf(sameNumber))
        throw DuplicateError("номер заказа " + std::to_string(order.number()) + " встречается дважды");

    if (order.isPaid()) {
        loaded.orders_.history_.add(order);
        return;
    }
    if (!loaded.tables_.findIf([&order](const Table& t) { return t.name() == order.tableName(); }))
        throw NotFoundError("открытый заказ №" + std::to_string(order.number()) +
            " привязан к несуществующему столу «" + order.tableName() + "»");
    loaded.orders_.openOrders_.add(order);
}

void DataStorage::finalizeLoaded(Cafe& loaded, int maxNumber) {
    for (const auto& table : loaded.tables_.all()) {
        if (table.status() == TableStatus::Unpaid &&
            !loaded.orders_.openOrders_.findIf([&table](const Order& o) { return o.number() == table.orderNumber(); }))
            throw ValidationError("у стола «" + table.name() + "» нет открытого заказа №" + std::to_string(table.orderNumber()));
        if (table.status() == TableStatus::Occupied &&
            !loaded.orders_.history_.findIf([&table](const Order& o) { return o.number() == table.orderNumber(); }))
            throw ValidationError("у стола «" + table.name() + "» нет закрытого заказа №" + std::to_string(table.orderNumber()));
    }

    for (const auto& order : loaded.orders_.history_.all()) {
        const EmployeePtr* slot = loaded.staff_.staff_.findIf(
            [&order](const EmployeePtr& e) { return e->phone() == order.employeePhone(); });
        if (slot != nullptr) (*slot)->addReceipt(order.number(), order.total());
    }
    loaded.orders_.nextNumber_ = maxNumber + 1;
    loaded.orders_.current_ = Order(loaded.orders_.nextNumber_);
}

void DataStorage::load(Cafe& cafe, const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in.is_open())
        throw FileError("Не удалось открыть файл для чтения (файл не найден или нет доступа)");

    Cafe loaded(false);
    PendingOrder pending;
    std::string line;
    int lineNo = 0;
    bool headerSeen = false;
    bool endSeen = false;
    bool adminSeen = false;
    int maxNumber = 0;

    auto finishOrder = [&pending, &loaded, &maxNumber]() {
        if (!pending.active) return;
        storeOrder(loaded, pending.buildOrder());
        if (pending.number > maxNumber) maxNumber = pending.number;
        pending = PendingOrder();
        };

    try {
        while (std::getline(in, line)) {
            ++lineNo;
            line = trim(line);
            if (line.empty() || line[0] == '#') continue;
            if (endSeen) throw ValidationError("после строки END есть лишние данные");
            if (consumeHeaderIfNeeded(line, headerSeen)) continue;

            std::vector<std::string> parts = split(line, '|');
            if (loadEntityRecord(loaded, parts, adminSeen)) continue;

            const std::string& tag = parts[0];
            if (tag == "ORDER") { finishOrder(); beginPendingOrder(pending, parts); }
            else if (tag == "LINE") appendPendingLine(pending, parts);
            else if (tag == "END") { finishOrder(); endSeen = true; }
            else throw ValidationError("неизвестная запись «" + tag + "»");
        }
    }
    catch (const CafeError& e) {
        throw ValidationError("Строка " + std::to_string(lineNo) + ": " + e.what());
    }

    verifyLoadedFlags(in.bad(), headerSeen, endSeen, adminSeen);
    finalizeLoaded(loaded, maxNumber);
    cafe = loaded;
    Logger::write("Данные загружены из файла: клиентов " + std::to_string(cafe.customers().all().size()) +
        ", закрытых заказов " + std::to_string(cafe.orders().history().size()) +
        ", комбо " + std::to_string(cafe.menu().combos().size()));
}

std::string ReportWriter::buildText(const Cafe& cafe) {
    ShiftReport r = CafeAnalytics::makeReport(cafe);
    std::string text;
    text += "ОТЧЁТ ЗА СМЕНУ (" + nowString() + ")\n";
    text += "==============================\n";
    text += "Закрытых заказов: " + std::to_string(r.receiptCount) + "\n";
    text += "Открытых заказов на столах: " + std::to_string(r.openOrders) + "\n";
    text += "Выручка: " + formatMoney(r.revenue) + "\n";
    text += "Скидок предоставлено: " + formatMoney(r.discountSum) + "\n";
    text += "Средний заказ: " + formatMoney(r.averageCheck) + "\n";
    text += "Самый большой заказ: " + formatMoney(r.maxCheck) + "\n";
    text += "Самый маленький заказ: " + formatMoney(r.minCheck) + "\n";

    text += "\nПо сотрудникам:\n";
    for (const auto& e : r.employees)
        text += "  " + e.name + ": заказов " + std::to_string(e.receipts) +
        ", выручка " + formatMoney(e.revenue) + "\n";

    text += "\nСамые продаваемые блюда:\n";
    if (r.topDishes.empty()) text += "  (продаж пока нет)\n";
    int place = 1;
    for (const auto& item : r.topDishes)
        text += "  " + std::to_string(place++) + ". " + item.first + " - " +
        std::to_string(item.second) + " порц.\n";

    text += "\nКлиенты по размеру скидки:\n";
    for (const auto& group : r.customersByDiscount)
        text += "  " + std::to_string(group.first) + "%: " + std::to_string(group.second) + " чел.\n";

    text += "\nМеню: в стоп-листе блюд - " + std::to_string(r.stoppedDishes) +
        ", разных ингредиентов - " + std::to_string(r.ingredientCount) + "\n";

    text += "\nВсе люди в системе:\n";
    for (const Person* person : CafeAnalytics::allPeople(cafe))
        text += "  [" + person->type() + "] " + person->fullName() +
        " - оборот " + formatMoney(person->turnover()) + "\n";
    return text;
}

void ReportWriter::saveReport(const Cafe& cafe, const std::filesystem::path& path) {
    std::ofstream out(path);
    if (!out.is_open()) throw FileError("Не удалось открыть файл отчёта для записи");
    out << buildText(cafe);
    out.flush();
    if (!out) throw FileError("Ошибка записи отчёта");
    Logger::write("Сохранён отчёт за смену");
}

void ReportWriter::saveReceipt(const Order& order, const std::filesystem::path& path) {
    std::ofstream out(path);
    if (!out.is_open()) throw FileError("Не удалось открыть файл чека для записи");
    out << toText(order);
    out.flush();
    if (!out) throw FileError("Ошибка записи чека");
    Logger::write("Сохранён чек заказа №" + std::to_string(order.number()));
}