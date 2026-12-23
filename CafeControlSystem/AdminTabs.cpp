#include "AdminTabs.h"

#include <QFileDialog>
#include <QFont>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <vector>

#include "Cafe.h"
#include "CafeAnalytics.h"
#include "Exceptions.h"
#include "Order.h"
#include "Storage.h"
#include "Utils.h"

CustomersTab::CustomersTab(Cafe& cafe, const UiCallbacks& callbacks, QWidget* parent)
    : QWidget(parent), cafe_(cafe), callbacks_(callbacks) {
    buildUi();
}

void CustomersTab::buildUi() {
    auto* layout = new QVBoxLayout(this);

    auto* top = new QHBoxLayout;
    customerSearch_ = new QLineEdit;
    customerSearch_->setPlaceholderText("Поиск по телефону");
    customerSearch_->setClearButtonEnabled(true);
    auto* addButton = new QPushButton("+ Добавить клиента");
    addButton->setProperty("primary", true);
    top->addWidget(customerSearch_, 1);
    top->addWidget(addButton);
    layout->addLayout(top);

    customersTable_ = new QTableWidget;
    UiUtils::setupTable(customersTable_, { "Фамилия", "Имя", "Телефон", "Накоплено", "Скидка", "Действия" });
    UiUtils::setupActionColumn(customersTable_, 5);
    customersTable_->horizontalHeader()->setSortIndicatorShown(true);
    layout->addWidget(customersTable_, 1);
    layout->addWidget(new QLabel("Нажмите на заголовок столбца, чтобы отсортировать."));

    connect(customerSearch_, &QLineEdit::textChanged, this, [this](const QString&) { refresh(); });
    connect(addButton, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() { addCustomerDialog(); });
        });
    connect(customersTable_->horizontalHeader(), &QHeaderView::sectionClicked, this, [this](int column) {
        if (column > 4) return;
        if (sortColumn_ == column) sortAsc_ = !sortAsc_;
        else { sortColumn_ = column; sortAsc_ = true; }
        callbacks_.later([this]() { refresh(); });
        });
}

void CustomersTab::addCustomerDialog() {
    QString surname, name, phone;
    if (!UiUtils::askPerson(this, "Новый клиент", surname, name, phone, true)) return;
    cafe_.customers().add(surname.toStdString(), name.toStdString(), phone.toStdString());
}

void CustomersTab::editCustomerDialog(const std::string& phone) {
    const Customer* customer = cafe_.customers().all().findIf(
        [&phone](const Customer& c) { return c.phone() == phone; });
    if (customer == nullptr) throw NotFoundError("Клиент с телефоном " + phone + " не найден");
    QString surname = UiUtils::q(customer->surname());
    QString name = UiUtils::q(customer->name());
    QString newPhone = UiUtils::q(customer->phone());
    if (!UiUtils::askPerson(this, "Изменить клиента", surname, name, newPhone, true)) return;
    cafe_.editCustomer(phone, surname.toStdString(), name.toStdString(), newPhone.toStdString());
}

void CustomersTab::refresh() {
    QString filter = customerSearch_->text().trimmed();
    std::vector<const Customer*> rows;
    for (const auto& customer : cafe_.customers().all().all()) {
        if (filter.isEmpty() || UiUtils::q(customer.phone()).contains(filter))
            rows.push_back(&customer);
    }

    std::stable_sort(rows.begin(), rows.end(), [this](const Customer* a, const Customer* b) {
        bool less = false;
        bool greater = false;
        switch (sortColumn_) {
        case 0: less = a->surname() < b->surname(); greater = b->surname() < a->surname(); break;
        case 1: less = a->name() < b->name(); greater = b->name() < a->name(); break;
        case 2: less = a->phone() < b->phone(); greater = b->phone() < a->phone(); break;
        case 3: less = a->totalSpent() < b->totalSpent(); greater = b->totalSpent() < a->totalSpent(); break;
        default: less = a->discountPercent() < b->discountPercent();
            greater = b->discountPercent() < a->discountPercent(); break;
        }
        return sortAsc_ ? less : greater;
        });
    customersTable_->horizontalHeader()->setSortIndicator(
        sortColumn_, sortAsc_ ? Qt::AscendingOrder : Qt::DescendingOrder);

    customersTable_->setRowCount(0);
    customersTable_->setRowCount(static_cast<int>(rows.size()));
    int row = 0;
    for (const Customer* customer : rows) {
        std::string phone = customer->phone();
        customersTable_->setItem(row, 0, UiUtils::cell(UiUtils::q(customer->surname())));
        customersTable_->setItem(row, 1, UiUtils::cell(UiUtils::q(customer->name())));
        customersTable_->setItem(row, 2, UiUtils::cell(UiUtils::q(phone)));
        customersTable_->setItem(row, 3, UiUtils::cell(UiUtils::q(formatMoney(customer->totalSpent())), true));
        customersTable_->setItem(row, 4, UiUtils::cell(QString::number(customer->discountPercent()) + "%", true));
        customersTable_->setCellWidget(row, 5, UiUtils::rowButtons({
            { "Изменить", [this, phone]() { editCustomerDialog(phone); } },
            { "Удалить", [this, phone]() {
                if (!UiUtils::confirm(this, "Удалить клиента с телефоном " + UiUtils::q(phone) + "?")) return;
                cafe_.removeCustomer(phone);
            }, true, true }
            }, callbacks_));
        ++row;
    }
    UiUtils::fitActionColumn(customersTable_, 5);
}

StaffTab::StaffTab(Cafe& cafe, const UiCallbacks& callbacks, QWidget* parent)
    : QWidget(parent), cafe_(cafe), callbacks_(callbacks) {
    buildUi();
}

void StaffTab::buildUi() {
    auto* layout = new QVBoxLayout(this);

    auto* top = new QHBoxLayout;
    staffInfo_ = new QLabel;
    addStaffButton_ = new QPushButton("+ Добавить сотрудника");
    addStaffButton_->setProperty("primary", true);
    top->addWidget(staffInfo_, 1);
    top->addWidget(addStaffButton_);
    layout->addLayout(top);

    staffTable_ = new QTableWidget;
    UiUtils::setupTable(staffTable_, { "Фамилия", "Имя", "Телефон", "Роль", "Заказов", "Выручка", "Действия" });
    UiUtils::setupActionColumn(staffTable_, 6);
    layout->addWidget(staffTable_, 1);
    layout->addWidget(new QLabel("«Выбрать» ставит сотрудника за кассу. Для администратора нужен пароль. "
        "Добавлять, изменять и удалять сотрудников может только администратор."));

    connect(addStaffButton_, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() { addStaffDialog(); });
        });
}

void StaffTab::addStaffDialog() {
    QString surname, name, phone;
    if (!UiUtils::askPerson(this, "Новый сотрудник", surname, name, phone, true)) return;
    cafe_.staff().add(surname.toStdString(), name.toStdString(), phone.toStdString());
}

void StaffTab::editStaffDialog(const std::string& phone) {
    const EmployeePtr* found = cafe_.staff().all().findIf(
        [&phone](const EmployeePtr& e) { return e->phone() == phone; });
    if (found == nullptr) throw NotFoundError("Сотрудник с телефоном " + phone + " не найден");
    QString surname = UiUtils::q((*found)->surname());
    QString name = UiUtils::q((*found)->name());
    QString shownPhone = UiUtils::q((*found)->phone());
    if (!UiUtils::askPerson(this, "Изменить сотрудника", surname, name, shownPhone, false)) return;
    cafe_.editEmployee(phone, surname.toStdString(), name.toStdString());
}

void StaffTab::refresh() {
    bool admin = cafe_.staff().isAdmin();
    addStaffButton_->setEnabled(admin);

    const EmployeePtr* active = cafe_.staff().all().findIf(
        [this](const EmployeePtr& e) { return e->phone() == cafe_.staff().activePhone(); });
    if (active == nullptr) {
        staffInfo_->setText("За кассой никто не выбран");
    }
    else {
        staffInfo_->setText(UiUtils::q("За кассой: " + (*active)->fullName() +
            (admin ? " (администратор: доступно редактирование)" : "")));
    }

    staffTable_->setRowCount(0);
    staffTable_->setRowCount(static_cast<int>(cafe_.staff().all().size()));
    int row = 0;
    for (const auto& employee : cafe_.staff().all().all()) {
        std::string phone = employee->phone();
        bool isActive = (phone == cafe_.staff().activePhone());
        bool isAdminRow = employee->isAdmin();

        std::array<QTableWidgetItem*, 6> items = {
            UiUtils::cell(UiUtils::q(employee->surname())),
            UiUtils::cell(UiUtils::q(employee->name())),
            UiUtils::cell(UiUtils::q(phone)),
            UiUtils::cell(UiUtils::q(employee->type())),
            UiUtils::cell(QString::number(static_cast<int>(employee->receipts().size())), true),
            UiUtils::cell(UiUtils::q(formatMoney(employee->turnover())), true)
        };
        for (int col = 0; col < 6; ++col) {
            if (isActive) {
                QFont font = items[col]->font();
                font.setBold(true);
                items[col]->setFont(font);
            }
            staffTable_->setItem(row, col, items[col]);
        }
        staffTable_->setCellWidget(row, 6, UiUtils::rowButtons({
            { "Выбрать", [this, phone]() { UiUtils::chooseEmployeeDialog(this, cafe_, phone); } },
            { "Изменить", [this, phone]() { editStaffDialog(phone); }, admin },
            { "Удалить", [this, phone]() {
                if (!UiUtils::confirm(this, "Удалить сотрудника с телефоном " + UiUtils::q(phone) + "?")) return;
                cafe_.removeEmployee(phone);
            }, admin && !isAdminRow, true }
            }, callbacks_));
        ++row;
    }
    UiUtils::fitActionColumn(staffTable_, 6);
}

TablesTab::TablesTab(Cafe& cafe, const UiCallbacks& callbacks, QWidget* parent)
    : QWidget(parent), cafe_(cafe), callbacks_(callbacks) {
    buildUi();
}

void TablesTab::buildUi() {
    auto* layout = new QVBoxLayout(this);

    auto* top = new QHBoxLayout;
    top->addStretch(1);
    addTableButton_ = new QPushButton("+ Добавить стол");
    addTableButton_->setProperty("primary", true);
    top->addWidget(addTableButton_);
    layout->addLayout(top);

    tablesAdminTable_ = new QTableWidget;
    UiUtils::setupTable(tablesAdminTable_, { "Название", "Состояние", "Действия" });
    UiUtils::setupActionColumn(tablesAdminTable_, 2);
    layout->addWidget(tablesAdminTable_, 1);
    layout->addWidget(new QLabel("Переименовать можно любой стол, удалить - только свободный."));

    connect(addTableButton_, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() {
            bool ok = false;
            QString name = QInputDialog::getText(this, "Новый стол", "Название стола:",
                QLineEdit::Normal, "", &ok);
            if (!ok) return;
            cafe_.addTable(name.toStdString());
            });
        });
}

void TablesTab::renameTableDialog(const std::string& tableName) {
    bool ok = false;
    QString name = QInputDialog::getText(this, "Переименовать стол", "Новое название:",
        QLineEdit::Normal, UiUtils::q(tableName), &ok);
    if (!ok) return;
    cafe_.renameTable(tableName, name.toStdString());
}

void TablesTab::refresh() {
    bool admin = cafe_.staff().isAdmin();
    addTableButton_->setEnabled(admin);
    tablesAdminTable_->setRowCount(0);
    tablesAdminTable_->setRowCount(static_cast<int>(cafe_.tables().size()));
    int row = 0;
    for (const Table& table : cafe_.tables().all()) {
        std::string name = table.name();
        tablesAdminTable_->setItem(row, 0, UiUtils::cell(UiUtils::q(name)));
        tablesAdminTable_->setItem(row, 1, UiUtils::cell(UiUtils::q(table.statusText())));
        tablesAdminTable_->setCellWidget(row, 2, UiUtils::rowButtons({
            { "Изменить название", [this, name]() { renameTableDialog(name); }, admin },
            { "Удалить", [this, name]() {
                if (!UiUtils::confirm(this, "Удалить стол «" + UiUtils::q(name) + "»?")) return;
                cafe_.removeTable(name);
            }, admin && table.isFree(), true }
            }, callbacks_));
        ++row;
    }
    UiUtils::fitActionColumn(tablesAdminTable_, 2);
}

OrdersTab::OrdersTab(Cafe& cafe, const UiCallbacks& callbacks, QWidget* parent)
    : QWidget(parent), cafe_(cafe), callbacks_(callbacks) {
    buildUi();
}

void OrdersTab::buildUi() {
    auto* layout = new QVBoxLayout(this);

    auto* filterBox = new QGroupBox("Поиск и фильтры");
    auto* filterLayout = new QHBoxLayout(filterBox);
    ordersSearchEdit_ = new QLineEdit;
    ordersSearchEdit_->setPlaceholderText("Номер чека");
    ordersSearchEdit_->setClearButtonEnabled(true);
    ordersDateEdit_ = new QLineEdit;
    ordersDateEdit_->setPlaceholderText("Дата, например 10.12.2026");
    ordersDateEdit_->setClearButtonEnabled(true);
    auto* resetButton = new QPushButton("Сбросить фильтры");
    filterLayout->addWidget(new QLabel("Номер:"));
    filterLayout->addWidget(ordersSearchEdit_, 1);
    filterLayout->addWidget(new QLabel("Дата:"));
    filterLayout->addWidget(ordersDateEdit_, 1);
    filterLayout->addWidget(resetButton);
    layout->addWidget(filterBox);

    connect(ordersSearchEdit_, &QLineEdit::textChanged, this, [this](const QString&) { refresh(); });
    connect(ordersDateEdit_, &QLineEdit::textChanged, this, [this](const QString&) { refresh(); });
    connect(resetButton, &QPushButton::clicked, this, [this]() {
        ordersSearchEdit_->clear();
        ordersDateEdit_->clear();
        });

    auto* top = new QHBoxLayout;
    ordersSummary_ = new QLabel;
    ordersSummary_->setProperty("role", "summary");
    auto* reportButton = new QPushButton("Отчёт за смену");
    auto* saveReportButton = new QPushButton("Сохранить отчёт в .txt");
    top->addWidget(ordersSummary_, 1);
    top->addWidget(reportButton);
    top->addWidget(saveReportButton);
    layout->addLayout(top);

    auto* splitter = new QSplitter;
    auto* listsWidget = new QWidget;
    auto* listsLayout = new QVBoxLayout(listsWidget);
    listsLayout->setContentsMargins(0, 0, 0, 0);

    openOrdersBox_ = new QGroupBox("Открытые заказы (счёт не оплачен)");
    auto* openLayout = new QVBoxLayout(openOrdersBox_);
    openOrdersTable_ = new QTableWidget;
    UiUtils::setupTable(openOrdersTable_, { "№", "Стол", "Сотрудник", "Клиент", "Итого", "Действия" });
    UiUtils::setupActionColumn(openOrdersTable_, 5);
    openLayout->addWidget(openOrdersTable_);

    closedOrdersBox_ = new QGroupBox("Закрытые заказы (оплачены)");
    auto* closedLayout = new QVBoxLayout(closedOrdersBox_);
    closedOrdersTable_ = new QTableWidget;
    UiUtils::setupTable(closedOrdersTable_, { "№", "Стол", "Дата", "Сотрудник", "Клиент", "Итого", "Действия" });
    UiUtils::setupActionColumn(closedOrdersTable_, 6);
    closedLayout->addWidget(closedOrdersTable_);

    listsLayout->addWidget(openOrdersBox_, 1);
    listsLayout->addWidget(closedOrdersBox_, 2);
    splitter->addWidget(listsWidget);

    auto* detailsBox = new QGroupBox("Информация о чеке");
    auto* detailsLayout = new QVBoxLayout(detailsBox);
    receiptTitle_ = new QLabel("Выберите заказ в списке слева");
    receiptTitle_->setProperty("role", "heading");
    receiptTitle_->setWordWrap(true);
    detailsLayout->addWidget(receiptTitle_);
    ordersPreview_ = new QPlainTextEdit;
    ordersPreview_->setReadOnly(true);
    QFont mono("Consolas");
    mono.setStyleHint(QFont::Monospace);
    ordersPreview_->setFont(mono);
    ordersPreview_->setPlaceholderText("Здесь будет чек: блюда, количество, цены на момент заказа, скидка, итог, комментарий.");
    detailsLayout->addWidget(ordersPreview_, 1);
    splitter->addWidget(detailsBox);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    layout->addWidget(splitter, 1);

    auto showFromRow = [this](QTableWidget* table, int row) {
        QTableWidgetItem* item = table->item(row, 0);
        if (item != nullptr) showReceipt(item->text().toInt());
        };
    connect(openOrdersTable_, &QTableWidget::cellClicked, this, [showFromRow, this](int row, int) {
        showFromRow(openOrdersTable_, row);
        });
    connect(closedOrdersTable_, &QTableWidget::cellClicked, this, [showFromRow, this](int row, int) {
        showFromRow(closedOrdersTable_, row);
        });
    connect(reportButton, &QPushButton::clicked, this, [this]() {
        receiptTitle_->setText("Отчёт за смену");
        ordersPreview_->setPlainText(UiUtils::q(ReportWriter::buildText(cafe_)));
        });
    connect(saveReportButton, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() {
            QString file = QFileDialog::getSaveFileName(this, "Сохранить отчёт", "otchet.txt",
                "Текстовые файлы (*.txt)");
            if (file.isEmpty()) return;
            ReportWriter::saveReport(cafe_, UiUtils::toPath(file));
            QMessageBox::information(this, "Готово", "Отчёт сохранён в файл:\n" + file);
            });
        });
}

void OrdersTab::showReceipt(int number) {
    auto sameNumber = [number](const Order& o) { return o.number() == number; };
    const Order* order = cafe_.orders().openOrders().findIf(sameNumber);
    if (order == nullptr) order = cafe_.orders().history().findIf(sameNumber);
    if (order == nullptr) return;
    QString where = order->tableName().empty() ? QString("быстрый заказ") : UiUtils::q(order->tableName());
    receiptTitle_->setText("Заказ №" + QString::number(number) + "  ·  " + where + "  ·  " +
        (order->isPaid() ? "оплачен" : "не оплачен"));
    ordersPreview_->setPlainText(UiUtils::q(toText(*order)));
}

bool OrdersTab::orderMatchesFilters(const Order& order) const {
    QString number = ordersSearchEdit_->text().trimmed();
    QString date = ordersDateEdit_->text().trimmed();
    if (!number.isEmpty() && !QString::number(order.number()).contains(number)) return false;
    if (!date.isEmpty() && !UiUtils::q(order.dateTime()).contains(date)) return false;
    return true;
}

void OrdersTab::refresh() {
    ShiftReport report = CafeAnalytics::makeReport(cafe_);
    ordersSummary_->setText(UiUtils::q("Закрытых: " + std::to_string(report.receiptCount) +
        "     Открытых: " + std::to_string(report.openOrders) +
        "     Выручка: " + formatMoney(report.revenue) +
        "     Скидки: " + formatMoney(report.discountSum) +
        "     Средний заказ: " + formatMoney(report.averageCheck)));

    std::vector<const Order*> shownOpen;
    for (const Order& order : cafe_.orders().openOrders().all())
        if (orderMatchesFilters(order)) shownOpen.push_back(&order);
    openOrdersBox_->setTitle("Открытые заказы (счёт не оплачен): " +
        QString::number(static_cast<int>(shownOpen.size())) +
        " из " + QString::number(static_cast<int>(cafe_.orders().openOrders().size())));
    openOrdersTable_->setRowCount(0);
    openOrdersTable_->setRowCount(static_cast<int>(shownOpen.size()));
    int row = 0;
    for (const Order* order : shownOpen) {
        int number = order->number();
        std::string tableName = order->tableName();
        openOrdersTable_->setItem(row, 0, UiUtils::cell(QString::number(number)));
        openOrdersTable_->setItem(row, 1, UiUtils::cell(UiUtils::q(tableName)));
        openOrdersTable_->setItem(row, 2, UiUtils::cell(UiUtils::q(order->employeeName())));
        openOrdersTable_->setItem(row, 3, UiUtils::cell(order->customerName().empty() ? QString("-") : UiUtils::q(order->customerName())));
        openOrdersTable_->setItem(row, 4, UiUtils::cell(UiUtils::q(formatMoney(order->total())), true));
        openOrdersTable_->setCellWidget(row, 5, UiUtils::rowButtons({
            { "Открыть", [this, number]() { showReceipt(number); } },
            { "Оплатить счёт", [this, tableName]() { cafe_.payTable(tableName); }, true, false, true }
            }, callbacks_));
        ++row;
    }
    UiUtils::fitActionColumn(openOrdersTable_, 5);

    std::vector<const Order*> shownClosed;
    const std::vector<Order>& closed = cafe_.orders().history().all();
    for (auto it = closed.rbegin(); it != closed.rend(); ++it)
        if (orderMatchesFilters(*it)) shownClosed.push_back(&*it);
    closedOrdersBox_->setTitle("Закрытые заказы (оплачены): " +
        QString::number(static_cast<int>(shownClosed.size())) +
        " из " + QString::number(static_cast<int>(closed.size())));
    closedOrdersTable_->setRowCount(0);
    closedOrdersTable_->setRowCount(static_cast<int>(shownClosed.size()));
    row = 0;
    for (const Order* order : shownClosed) {
        int number = order->number();
        closedOrdersTable_->setItem(row, 0, UiUtils::cell(QString::number(number)));
        closedOrdersTable_->setItem(row, 1, UiUtils::cell(order->tableName().empty() ? QString("Быстрый") : UiUtils::q(order->tableName())));
        closedOrdersTable_->setItem(row, 2, UiUtils::cell(UiUtils::q(order->dateTime())));
        closedOrdersTable_->setItem(row, 3, UiUtils::cell(UiUtils::q(order->employeeName())));
        closedOrdersTable_->setItem(row, 4, UiUtils::cell(order->customerName().empty() ? QString("-") : UiUtils::q(order->customerName())));
        closedOrdersTable_->setItem(row, 5, UiUtils::cell(UiUtils::q(formatMoney(order->total())), true));
        closedOrdersTable_->setCellWidget(row, 6, UiUtils::rowButtons({
            { "Открыть", [this, number]() { showReceipt(number); } },
            { "Сохранить в .txt", [this, number]() {
                const Order* found = cafe_.orders().history().findIf(
                    [number](const Order& o) { return o.number() == number; });
                if (found == nullptr) throw NotFoundError("Заказ не найден");
                QString file = QFileDialog::getSaveFileName(
                    this, "Сохранить чек", QString("chek_%1.txt").arg(number),
                    "Текстовые файлы (*.txt)");
                if (file.isEmpty()) return;
                ReportWriter::saveReceipt(*found, UiUtils::toPath(file));
                QMessageBox::information(this, "Готово", "Чек сохранён в файл:\n" + file);
            } }
            }, callbacks_));
        ++row;
    }
    UiUtils::fitActionColumn(closedOrdersTable_, 6);
}