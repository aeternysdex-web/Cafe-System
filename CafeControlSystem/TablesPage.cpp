#include "TablesPage.h"

#include <QAction>
#include <QBrush>
#include <QColor>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QTableWidget>
#include <QVBoxLayout>
#include <memory>
#include <utility>

#include "Cafe.h"
#include "Exceptions.h"
#include "Order.h"
#include "Theme.h"
#include "Utils.h"

TablesPage::TablesPage(Cafe& cafe, const UiCallbacks& callbacks, TablesPageActions actions,
    QWidget* parent)
    : QWidget(parent), cafe_(cafe), callbacks_(callbacks), actions_(std::move(actions)) {
    buildUi();
}

void TablesPage::buildUi() {
    auto* layout = new QVBoxLayout(this);

    auto* bar = new QFrame;
    bar->setObjectName("topBar");
    auto* barLayout = new QHBoxLayout(bar);
    auto* barLeft = new QHBoxLayout;
    auto* settingsButton = new QPushButton("⚙  Настройки");
    employeeBox_ = new QComboBox;
    employeeBox_->setPlaceholderText("— выберите сотрудника —");
    barLeft->addWidget(settingsButton);
    barLeft->addWidget(employeeBox_, 1);
    auto* barRight = new QHBoxLayout;
    auto* tableOrderButton = new QPushButton("Заказ на стол");
    tableOrderButton->setProperty("primary", true);
    auto* quickButton = new QPushButton("Быстрый заказ");
    quickButton->setProperty("caramel", true);
    barRight->addStretch(1);
    barRight->addWidget(tableOrderButton);
    barRight->addWidget(quickButton);
    barLayout->addLayout(barLeft, 1);
    barLayout->addLayout(barRight, 1);
    layout->addWidget(bar);

    connect(settingsButton, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() { actions_.onOpenSettings(); });
        });
    connect(tableOrderButton, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() { chooseTableForOrder(); });
        });
    connect(quickButton, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() { actions_.onOpenOrder(""); });
        });
    connect(employeeBox_, &QComboBox::activated, this, [this](int index) {
        std::string phone = employeeBox_->itemData(index).toString().toStdString();
        callbacks_.act([this, phone]() { UiUtils::chooseEmployeeDialog(this, cafe_, phone); });
        });

    auto* body = new QHBoxLayout;

    auto* tablesBox = new QGroupBox("Столы");
    auto* tablesLayout = new QVBoxLayout(tablesBox);
    auto* legend = new QHBoxLayout;
    auto addLegend = [&legend](const char* status, const QString& label) {
        auto* mark = new QLabel;
        mark->setProperty("legend", QString::fromLatin1(status));
        legend->addWidget(mark);
        legend->addWidget(new QLabel(label));
        legend->addSpacing(18);
        };
    addLegend("free", "свободен");
    addLegend("occupied", "занят");
    addLegend("unpaid", "не оплачен");
    legend->addStretch(1);
    tablesLayout->addLayout(legend);

    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->viewport()->setAutoFillBackground(false);
    tablesContainer_ = new QWidget;
    tablesGrid_ = new QGridLayout(tablesContainer_);
    tablesGrid_->setSpacing(12);
    scroll->setWidget(tablesContainer_);
    tablesContainer_->setAutoFillBackground(false);
    tablesLayout->addWidget(scroll, 1);

    auto* ordersBox = new QGroupBox("Текущие заказы");
    auto* ordersLayout = new QVBoxLayout(ordersBox);
    currentOrdersTable_ = new QTableWidget;
    UiUtils::setupTable(currentOrdersTable_, { "Стол", "Статус", "Сумма" });
    ordersLayout->addWidget(currentOrdersTable_, 1);
    ordersLayout->addWidget(new QLabel("Неоплаченный заказ можно открыть для правки: клик по столу или двойной клик по строке."));
    connect(currentOrdersTable_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        QTableWidgetItem* item = currentOrdersTable_->item(row, 0);
        if (item == nullptr) return;
        std::string name = item->text().toStdString();
        callbacks_.act([this, name]() { tableClicked(name); });
        });

    body->addWidget(tablesBox, 1);
    body->addWidget(ordersBox, 1);
    layout->addLayout(body, 1);
}

const Order* TablesPage::orderOfTable(const Table& table) const {
    auto sameNumber = [&table](const Order& o) { return o.number() == table.orderNumber(); };
    if (table.status() == TableStatus::Unpaid) return cafe_.orders().openOrders().findIf(sameNumber);
    if (table.status() == TableStatus::Occupied) return cafe_.orders().history().findIf(sameNumber);
    return nullptr;
}

void TablesPage::refresh() {
    employeeBox_->blockSignals(true);
    employeeBox_->clear();
    int currentIndex = -1;
    for (const auto& employee : cafe_.staff().all().all()) {
        QString title = UiUtils::q(employee->fullName());
        if (employee->isAdmin()) title += " (администратор)";
        employeeBox_->addItem(title, UiUtils::q(employee->phone()));
        if (employee->phone() == cafe_.staff().activePhone()) currentIndex = employeeBox_->count() - 1;
    }
    employeeBox_->setCurrentIndex(currentIndex);
    employeeBox_->blockSignals(false);

    refreshTablesGrid();
    refreshCurrentOrders();
}

void TablesPage::refreshTablesGrid() {
    while (std::unique_ptr<QLayoutItem> item{ tablesGrid_->takeAt(0) }) {
        std::unique_ptr<QWidget> widget{ item->widget() };
    }
    const int columns = 3;
    int index = 0;
    for (const Table& table : cafe_.tables().all()) {
        std::string name = table.name();
        QString status = "free";
        if (table.status() == TableStatus::Unpaid) status = "unpaid";
        if (table.status() == TableStatus::Occupied) status = "occupied";

        auto* cellBox = new QWidget;
        auto* cellLayout = new QGridLayout(cellBox);
        cellLayout->setContentsMargins(0, 0, 0, 0);

        auto* big = new QPushButton(UiUtils::q(name) + "\n" + UiUtils::q(table.statusText()));
        big->setProperty("tableStatus", status);
        big->setMinimumHeight(96);
        big->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        connect(big, &QPushButton::clicked, this, [this, name]() {
            callbacks_.act([this, name]() { tableClicked(name); });
            });
        cellLayout->addWidget(big, 0, 0);

        if (!table.isFree()) {
            auto* dots = new QPushButton("⋮");
            dots->setProperty("dots", true);
            dots->setProperty("dotsStatus", status);
            dots->setCursor(Qt::PointingHandCursor);
            dots->setFixedSize(32, 30);
            connect(dots, &QPushButton::clicked, this, [this, name, dots]() {
                callbacks_.later([this, name, dots]() { showTableMenu(name, dots); });
                });
            cellLayout->addWidget(dots, 0, 0, Qt::AlignTop | Qt::AlignRight);
        }
        tablesGrid_->addWidget(cellBox, index / columns, index % columns);
        ++index;
    }
    tablesGrid_->setRowStretch(index / columns + 1, 1);
}

void TablesPage::refreshCurrentOrders() {
    currentOrdersTable_->setRowCount(0);
    int busy = 0;
    for (const Table& table : cafe_.tables().all())
        if (!table.isFree()) ++busy;
    currentOrdersTable_->setRowCount(busy);
    int row = 0;
    for (const Table& table : cafe_.tables().all()) {
        if (table.isFree()) continue;
        const Order* order = orderOfTable(table);
        QColor color(table.status() == TableStatus::Unpaid ? Theme::tableUnpaid : Theme::tableBusy);
        auto* statusItem = UiUtils::cell(UiUtils::q(table.statusText()));
        statusItem->setBackground(QBrush(color));
        statusItem->setForeground(QBrush(Theme::textOn(color)));
        currentOrdersTable_->setItem(row, 0, UiUtils::cell(UiUtils::q(table.name())));
        currentOrdersTable_->setItem(row, 1, statusItem);
        currentOrdersTable_->setItem(row, 2, UiUtils::cell(order ? UiUtils::q(formatMoney(order->total())) : QString("-"), true));
        ++row;
    }
}

void TablesPage::tableClicked(const std::string& tableName) {
    const Table* table = cafe_.tables().findIf([&tableName](const Table& t) { return t.name() == tableName; });
    if (table == nullptr) throw NotFoundError("Стол «" + tableName + "» не найден");
    if (table->isFree()) {
        actions_.onOpenOrder(tableName);
        return;
    }
    if (table->status() == TableStatus::Unpaid) {
        actions_.onEditOrder(tableName);
        return;
    }
    const Order* order = orderOfTable(*table);
    if (order != nullptr)
        QMessageBox::information(this, UiUtils::q(tableName + " (" + table->statusText() + ")"),
            UiUtils::q(toText(*order)));
}

void TablesPage::showTableMenu(const std::string& tableName, QWidget* anchor) {
    const Table* table = cafe_.tables().findIf([&tableName](const Table& t) { return t.name() == tableName; });
    if (table == nullptr || table->isFree()) return;
    QMenu menu(this);
    QAction* payAction = nullptr;
    QAction* releaseAction = nullptr;
    if (table->status() == TableStatus::Unpaid) payAction = menu.addAction("Оплатить счёт");
    if (table->status() == TableStatus::Occupied) releaseAction = menu.addAction("Освободить стол");
    QAction* moveAction = menu.addAction("Перенести на другой стол");
    QAction* chosen = menu.exec(anchor->mapToGlobal(QPoint(0, anchor->height())));
    if (chosen == nullptr) return;
    if (chosen == payAction) {
        callbacks_.act([this, tableName]() { cafe_.payTable(tableName); });
    }
    else if (chosen == releaseAction) {
        callbacks_.act([this, tableName]() { cafe_.releaseTable(tableName); });
    }
    else if (chosen == moveAction) {
        callbacks_.act([this, tableName]() { moveTableDialog(tableName); });
    }
}

QStringList TablesPage::freeTableNames() const {
    QStringList names;
    for (const Table& table : cafe_.tables().all())
        if (table.isFree()) names << UiUtils::q(table.name());
    return names;
}

void TablesPage::chooseTableForOrder() {
    QStringList names = freeTableNames();
    if (names.isEmpty()) throw RuleViolationError("Свободных столов нет");
    bool ok = false;
    QString chosen = QInputDialog::getItem(this, "Заказ на стол", "Выберите свободный стол:",
        names, 0, false, &ok);
    if (!ok) return;
    actions_.onOpenOrder(chosen.toStdString());
}

void TablesPage::moveTableDialog(const std::string& from) {
    QStringList names = freeTableNames();
    if (names.isEmpty()) throw RuleViolationError("Нет свободных столов для переноса");
    bool ok = false;
    QString chosen = QInputDialog::getItem(this, "Перенос заказа",
        UiUtils::q("Куда перенести заказ стола «" + from + "»?"),
        names, 0, false, &ok);
    if (!ok) return;
    cafe_.moveTable(from, chosen.toStdString());
}