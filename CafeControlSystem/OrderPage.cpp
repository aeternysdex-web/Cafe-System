#include "OrderPage.h"

#include <QBrush>
#include <QColor>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cstddef>
#include <map>
#include <memory>
#include <utility>
#include <vector>

#include "Cafe.h"
#include "Combo.h"
#include "Menu.h"
#include "MenuCatalog.h"
#include "Order.h"
#include "Theme.h"
#include "Utils.h"

namespace {

    struct CartDisplayRow {
        CartDisplayRow(bool combo, std::string rowKey, QString rowTitle,
            double price, int qty, double totalSum)
            : isCombo(combo), key(std::move(rowKey)), title(std::move(rowTitle)),
            unitPrice(price), quantity(qty), sum(totalSum) {}

        bool isCombo = false;
        std::string key;
        QString title;
        double unitPrice = 0.0;
        int quantity = 0;
        double sum = 0.0;
    };

    void appendCartLine(const Order& order, const OrderLine& line,
        std::vector<CartDisplayRow>& displayRows,
        std::map<std::string, std::size_t, std::less<>>& comboRowIndex,
        std::map<std::string, std::vector<std::string>, std::less<>>& comboDishes) {
        if (!line.isFromCombo()) {
            displayRows.emplace_back(false, line.dishName(), UiUtils::q(line.dishName()),
                line.price(), line.quantity(), line.sum());
            return;
        }
        const std::string& combo = line.comboName();
        auto it = comboRowIndex.find(combo);
        if (it == comboRowIndex.end()) {
            comboRowIndex[combo] = displayRows.size();
            comboDishes[combo].push_back(line.dishName());
            displayRows.emplace_back(true, combo,
                UiUtils::q("Комбо «" + combo + "»\nСостав: " + line.dishName()),
                0.0, order.comboQuantity(combo), line.sum());
            return;
        }
        CartDisplayRow& existing = displayRows[it->second];
        existing.sum += line.sum();
        auto& dishes = comboDishes[combo];
        if (std::find(dishes.begin(), dishes.end(), line.dishName()) == dishes.end()) {
            dishes.push_back(line.dishName());
            existing.title += UiUtils::q(", " + line.dishName());
        }
    }

}

OrderPage::OrderPage(Cafe& cafe, const UiCallbacks& callbacks, std::function<void()> onLeave,
    QWidget* parent)
    : QWidget(parent), cafe_(cafe), callbacks_(callbacks), onLeave_(std::move(onLeave)) {
    buildUi();
}

void OrderPage::buildUi() {
    auto* layout = new QVBoxLayout(this);

    QPushButton* backButton = nullptr;
    layout->addWidget(UiUtils::makeTopBar(backButton, orderTitle_, "Заказ"));
    connect(backButton, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() { leave(); });
        });

    auto* body = new QHBoxLayout;
    body->addWidget(buildLeftMenuBox(), 1);
    body->addWidget(buildRightCartBox(), 1);
    layout->addLayout(body, 1);
}

QWidget* OrderPage::buildLeftMenuBox() {
    auto* left = new QGroupBox("Меню");
    auto* leftLayout = new QVBoxLayout(left);

    orderDishSearch_ = new QLineEdit;
    orderDishSearch_->setPlaceholderText("Поиск блюда или комбо по названию (по всему меню)");
    orderDishSearch_->setClearButtonEnabled(true);
    leftLayout->addWidget(orderDishSearch_);
    connect(orderDishSearch_, &QLineEdit::textChanged, this, [this](const QString&) { refresh(); });

    cashStack_ = new QStackedWidget;

    auto* categoryPage = new QWidget;
    auto* categoryLayout = new QVBoxLayout(categoryPage);
    categoryLayout->setContentsMargins(0, 0, 0, 0);
    categoryLayout->addWidget(new QLabel("1. Выберите категорию:"));
    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->viewport()->setAutoFillBackground(false);
    categoryContainer_ = new QWidget;
    categoryGrid_ = new QGridLayout(categoryContainer_);
    categoryGrid_->setSpacing(10);
    scroll->setWidget(categoryContainer_);
    categoryContainer_->setAutoFillBackground(false);
    categoryLayout->addWidget(scroll, 1);
    cashStack_->addWidget(categoryPage);

    auto* dishPage = new QWidget;
    auto* dishLayout = new QVBoxLayout(dishPage);
    dishLayout->setContentsMargins(0, 0, 0, 0);
    auto* dishTop = new QHBoxLayout;
    auto* categoriesButton = new QPushButton("← К категориям");
    openCategoryLabel_ = new QLabel;
    openCategoryLabel_->setAlignment(Qt::AlignCenter);
    dishTop->addWidget(categoriesButton);
    dishTop->addWidget(openCategoryLabel_, 1);
    dishLayout->addLayout(dishTop);
    dishLayout->addWidget(new QLabel("2. Двойной клик или перетащите позицию в заказ справа:"));
    dishList_ = new QListWidget;
    dishList_->setStyleSheet("QListWidget::item { padding: 6px; }");
    dishList_->setDragEnabled(true);
    dishList_->setDragDropMode(QAbstractItemView::DragOnly);
    dishList_->setDefaultDropAction(Qt::CopyAction);
    dishLayout->addWidget(dishList_, 1);
    dishInfo_ = new QLabel;
    dishInfo_->setWordWrap(true);
    dishInfo_->setTextFormat(Qt::RichText);
    dishInfo_->setProperty("role", "info");
    dishLayout->addWidget(dishInfo_);
    cashStack_->addWidget(dishPage);

    connect(categoriesButton, &QPushButton::clicked, this, [this]() {
        if (!orderDishSearch_->text().isEmpty()) {
            browse_.openCategory.clear();
            clearSearchState();
            refresh();
        }
        cashStack_->setCurrentIndex(0);
        });
    connect(dishList_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        browse_.infoDish = item->data(Qt::UserRole).toString().toStdString();
        browse_.infoIsCombo = item->data(Qt::UserRole + 1).toBool();
        showDishInfo(browse_.infoDish, browse_.infoIsCombo);
        });
    connect(dishList_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        std::string name = item->data(Qt::UserRole).toString().toStdString();
        bool isCombo = item->data(Qt::UserRole + 1).toBool();
        callbacks_.act([this, name, isCombo]() {
            if (isCombo) cafe_.orders().addComboToOrder(cafe_.menu(), name, 1);
            else cafe_.orders().addToOrder(cafe_.menu(), name, 1);
            });
        });
    leftLayout->addWidget(cashStack_, 1);
    return left;
}

QWidget* OrderPage::buildRightCartBox() {
    auto* right = new QGroupBox("Клиент и заказ");
    auto* rightLayout = new QVBoxLayout(right);

    auto* customerRow = new QHBoxLayout;
    customerRow->addWidget(new QLabel("Клиент:"));
    customerPhoneEdit_ = new QLineEdit;
    customerPhoneEdit_->setPlaceholderText("телефон клиента (можно часть номера)");
    auto* findButton = new QPushButton("Найти");
    auto* newCustomerButton = new QPushButton("+ Новый клиент");
    auto* resetButton = new QPushButton("Без клиента");
    customerRow->addWidget(customerPhoneEdit_, 1);
    customerRow->addWidget(findButton);
    customerRow->addWidget(newCustomerButton);
    customerRow->addWidget(resetButton);
    rightLayout->addLayout(customerRow);
    customerLabel_ = new QLabel;
    rightLayout->addWidget(customerLabel_);
    connect(findButton, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() { useCustomerFromEdit(); });
        });
    connect(customerPhoneEdit_, &QLineEdit::returnPressed, this, [this]() {
        callbacks_.act([this]() { useCustomerFromEdit(); });
        });
    connect(newCustomerButton, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() { addCustomerToOrder(); });
        });
    connect(resetButton, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() { cafe_.orders().clearCustomer(); });
        });

    rightLayout->addWidget(new QLabel("Заказ (перетащите сюда блюдо или комбо):"));
    orderTable_ = new QTableWidget;
    UiUtils::setupTable(orderTable_, { "Блюдо", "Цена", "Количество", "Сумма", "" });
    orderTable_->setWordWrap(true);
    orderTable_->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    orderTable_->verticalHeader()->setMinimumSectionSize(48);
    orderTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    orderTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    UiUtils::setupActionColumn(orderTable_, 2);
    orderTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    UiUtils::setupActionColumn(orderTable_, 4);
    orderTable_->setAcceptDrops(true);
    orderTable_->viewport()->setAcceptDrops(true);
    orderTable_->setDragDropMode(QAbstractItemView::DropOnly);
    auto* dropFilter = new TableDropFilter(orderTable_, [this](const QString& name, bool isCombo) {
        std::string itemName = name.toStdString();
        callbacks_.act([this, itemName, isCombo]() {
            if (isCombo) cafe_.orders().addComboToOrder(cafe_.menu(), itemName, 1);
            else cafe_.orders().addToOrder(cafe_.menu(), itemName, 1);
            });
        });
    orderTable_->installEventFilter(dropFilter);
    orderTable_->viewport()->installEventFilter(dropFilter);
    rightLayout->addWidget(orderTable_, 1);

    auto* commentRow = new QHBoxLayout;
    commentRow->addWidget(new QLabel("Комментарий:"));
    commentEdit_ = new QLineEdit;
    commentRow->addWidget(commentEdit_, 1);
    rightLayout->addLayout(commentRow);
    connect(commentEdit_, &QLineEdit::textEdited, this, [this](const QString& text) {
        if (cafe_.orders().hasDraft()) cafe_.orders().setComment(text.toStdString());
        });
    connect(commentEdit_, &QLineEdit::editingFinished, this, [this]() {
        if (!cafe_.orders().hasDraft()) return;
        cafe_.orders().setComment(commentEdit_->text().toStdString());
        commentEdit_->setText(UiUtils::q(cafe_.orders().current().comment()));
        });

    totalLabel_ = new QLabel;
    totalLabel_->setProperty("role", "totalCard");
    totalLabel_->setTextFormat(Qt::RichText);
    rightLayout->addWidget(totalLabel_);

    auto* buttonRow = new QHBoxLayout;
    auto* clearButton = new QPushButton("Очистить заказ");
    precheckButton_ = new QPushButton("Пречек");
    precheckButton_->setProperty("caramel", true);
    auto* payButton = new QPushButton("Оплатить");
    payButton->setProperty("primary", true);
    buttonRow->addWidget(clearButton);
    buttonRow->addStretch(1);
    buttonRow->addWidget(precheckButton_);
    buttonRow->addWidget(payButton);
    rightLayout->addLayout(buttonRow);
    connect(clearButton, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() {
            cafe_.orders().clearCurrentOrder(cafe_.menu());
            commentEdit_->clear();
            });
        });
    connect(precheckButton_, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() { sendPrecheck(); });
        });
    connect(payButton, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() { payOrder(); });
        });
    return right;
}

void OrderPage::clearSearchState() {
    browse_.openCategory.clear();
    browse_.infoDish.clear();
    browse_.infoIsCombo = false;
    if (orderDishSearch_ != nullptr) {
        orderDishSearch_->blockSignals(true);
        orderDishSearch_->clear();
        orderDishSearch_->blockSignals(false);
    }
}

void OrderPage::resetOrderViewState() {
    clearSearchState();
    commentEdit_->clear();
    cashStack_->setCurrentIndex(0);
}

void OrderPage::openNew(const std::string& tableName) {
    cafe_.startOrder(tableName);
    resetOrderViewState();
}

void OrderPage::openEdit(const std::string& tableName) {
    cafe_.editOrder(tableName);
    resetOrderViewState();
}

void OrderPage::leave() {
    if (cafe_.orders().hasDraft()) {
        if (cafe_.orders().draftChanged() &&
            !UiUtils::confirm(this, cafe_.orders().isEditingOrder()
                ? "Выйти без сохранения? Изменения заказа будут отменены."
                : "Выйти без сохранения? Блюда из заказа будут убраны."))
            return;
        cafe_.cancelOrder();
    }
    onLeave_();
}

void OrderPage::sendPrecheck() {
    cafe_.orders().setComment(commentEdit_->text().toStdString());
    std::string table = cafe_.orders().current().tableName();
    int number = cafe_.orders().current().number();
    bool editing = cafe_.orders().isEditingOrder();
    cafe_.sendPrecheck();
    commentEdit_->clear();
    onLeave_();
    if (editing) {
        QMessageBox::information(this, "Изменения сохранены",
            UiUtils::q("Заказ №" + std::to_string(number) + " обновлён.\n" + table + " ожидает оплаты."));
    }
    else {
        QMessageBox::information(this, "Пречек оформлен",
            UiUtils::q("Заказ №" + std::to_string(number) + " отправлен на кухню.\n" + table +
                " ожидает оплаты."));
    }
}

void OrderPage::payOrder() {
    cafe_.orders().setComment(commentEdit_->text().toStdString());
    double total = cafe_.orders().current().total();
    int number = cafe_.payCurrentOrder();
    commentEdit_->clear();
    onLeave_();
    QMessageBox::information(this, "Заказ оплачен",
        UiUtils::q("Заказ №" + std::to_string(number) + " оплачен.\nИтого: " + formatMoney(total)));
}

void OrderPage::useCustomerFromEdit() {
    const Customer& found = cafe_.customers().findByPhonePart(customerPhoneEdit_->text().toStdString());
    cafe_.orders().setCustomer(found);
    customerPhoneEdit_->clear();
}

void OrderPage::addCustomerToOrder() {
    QString surname, name, phone;
    if (!UiUtils::askPerson(this, "Новый клиент", surname, name, phone, true)) return;
    cafe_.customers().add(surname.toStdString(), name.toStdString(), phone.toStdString());
    cafe_.orders().setCustomer(cafe_.customers().get(trim(phone.toStdString())));
}

void OrderPage::showDishInfo(const std::string& name, bool isCombo) {
    if (isCombo) {
        const Combo* combo = cafe_.menu().findCombo(name);
        if (combo == nullptr) {
            dishInfo_->setText("Нажмите на блюдо или комбо, чтобы увидеть состав.");
            return;
        }
        QStringList parts;
        for (const std::string& dishName : combo->dishNames()) {
            const Dish* dish = cafe_.menu().findDish(dishName);
            QString item = UiUtils::q(dishName).toHtmlEscaped();
            if (dish != nullptr) item += " (" + UiUtils::q(formatMoney(dish->price())) + ")";
            parts << item;
        }
        QString text = "<b>" + UiUtils::q(combo->name()).toHtmlEscaped() + "</b> · Комбо (скидка " +
            QString::number(combo->discountPercent()) + "%)";
        text += "<br>Состав: " + parts.join(", ");
        text += "<br>Без скидки: " + UiUtils::q(formatMoney(cafe_.menu().comboOriginalPrice(*combo))) +
            " · Со скидкой: <b>" + UiUtils::q(formatMoney(cafe_.menu().comboFinalPrice(*combo))) + "</b>";
        text += "<br>Статус: " + UiUtils::q(cafe_.menu().comboStatusText(*combo)).toHtmlEscaped();
        dishInfo_->setText(text);
        return;
    }

    const Dish* dish = cafe_.menu().findDish(name);
    if (dish == nullptr) {
        dishInfo_->setText("Нажмите на блюдо или комбо, чтобы увидеть состав.");
        return;
    }
    QString text = "<b>" + UiUtils::q(dish->name()).toHtmlEscaped() + "</b>";
    if (dish->amount() > 0) text += " · " + UiUtils::q(dish->amountText()).toHtmlEscaped();
    text += "<br>Состав: " + UiUtils::q(dish->ingredientsText()).toHtmlEscaped();
    text += dish->isMadeToOrder() ? QString("<br>Готовится под заказ")
        : "<br>Остаток порций: " + QString::number(dish->portions());
    if (dish->isStopped()) text += " (блюдо в стоп-листе)";
    dishInfo_->setText(text);
}

void OrderPage::populateCategories() {
    while (std::unique_ptr<QLayoutItem> item{ categoryGrid_->takeAt(0) }) {
        std::unique_ptr<QWidget> widget{ item->widget() };
    }
    int index = 0;
    for (const auto& category : cafe_.menu().categories().all()) {
        std::string name = category.name();
        auto* button = new QPushButton(UiUtils::q(name));
        button->setStyleSheet(Theme::categoryButtonStyle(
            UiUtils::categoryColor(cafe_, name), name == browse_.openCategory));
        button->setMinimumHeight(84);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        connect(button, &QPushButton::clicked, this, [this, name]() {
            callbacks_.later([this, name]() {
                browse_.openCategory = name;
                browse_.infoDish.clear();
                browse_.infoIsCombo = false;
                refresh();
                cashStack_->setCurrentIndex(1);
                });
            });
        categoryGrid_->addWidget(button, index / 2, index % 2);
        ++index;
    }
    categoryGrid_->setRowStretch(index / 2 + 1, 1);
}

void OrderPage::addDishItem(const Dish& dish, const QString& categoryTitle) {
    QString text = UiUtils::q(dish.name());
    if (dish.amount() > 0) text += "  ·  " + UiUtils::q(dish.amountText());
    if (!categoryTitle.isEmpty()) text += "  ·  " + categoryTitle;
    text += "\n" + UiUtils::q(formatMoney(dish.price()));
    text += dish.isMadeToOrder() ? QString("   ·   готовится под заказ")
        : "   ·   осталось " + QString::number(dish.portions());
    if (dish.isStopped()) text += "   ·   СТОП-ЛИСТ";
    auto* item = new QListWidgetItem(text, dishList_);
    item->setData(Qt::UserRole, UiUtils::q(dish.name()));
    item->setData(Qt::UserRole + 1, false);
    bool unavailable = dish.isStopped() || (!dish.isMadeToOrder() && dish.portions() == 0);
    if (unavailable) item->setForeground(QBrush(QColor(Theme::textMuted)));
}

void OrderPage::addComboItem(const Combo& combo, bool showTag) {
    double orig = cafe_.menu().comboOriginalPrice(combo);
    double finalPrice = cafe_.menu().comboFinalPrice(combo);
    QString text = UiUtils::q(combo.name());
    if (showTag) text += "  ·  Комбо";
    text += "\n" + UiUtils::q(formatMoney(finalPrice)) + " (вместо " + UiUtils::q(formatMoney(orig)) +
        ", -" + QString::number(combo.discountPercent()) + "%)   ·   " + UiUtils::q(combo.dishesText());
    bool available = cafe_.menu().isComboAvailable(combo);
    if (!available) text += "   ·   НЕДОСТУПНО";
    auto* item = new QListWidgetItem(text, dishList_);
    item->setData(Qt::UserRole, UiUtils::q(combo.name()));
    item->setData(Qt::UserRole + 1, true);
    if (!available) item->setForeground(QBrush(QColor(Theme::textMuted)));
}

void OrderPage::populateSearchResults(const QString& query) {
    int foundCount = 0;
    for (const auto& category : cafe_.menu().categories().all()) {
        for (const auto& dish : category.dishes()) {
            if (!UiUtils::q(dish.name()).contains(query, Qt::CaseInsensitive)) continue;
            addDishItem(dish, UiUtils::q(category.name()));
            ++foundCount;
        }
    }
    for (const auto& combo : cafe_.menu().combos().all()) {
        if (!UiUtils::q(combo.name()).contains(query, Qt::CaseInsensitive)) continue;
        addComboItem(combo, true);
        ++foundCount;
    }
    openCategoryLabel_->setText("Поиск «" + query + "»: найдено " + QString::number(foundCount));
    openCategoryLabel_->setStyleSheet(Theme::categoryLabelStyle(QColor(Theme::headerBg)));
    cashStack_->setCurrentIndex(1);
}

void OrderPage::populateComboList() {
    QColor color = UiUtils::categoryColor(cafe_, MenuCatalog::COMBO_CATEGORY);
    openCategoryLabel_->setText(UiUtils::q(MenuCatalog::COMBO_CATEGORY));
    openCategoryLabel_->setStyleSheet(Theme::categoryLabelStyle(color));
    for (const auto& combo : cafe_.menu().combos().all()) {
        addComboItem(combo, false);
    }
}

void OrderPage::populateCategoryDishes() {
    const Category* open = cafe_.menu().categories().findIf(
        [this](const Category& c) { return c.name() == browse_.openCategory; });
    if (open == nullptr) {
        browse_.openCategory.clear();
        cashStack_->setCurrentIndex(0);
        return;
    }
    QColor color = UiUtils::categoryColor(cafe_, open->name());
    openCategoryLabel_->setText(UiUtils::q(open->name()));
    openCategoryLabel_->setStyleSheet(Theme::categoryLabelStyle(color));
    for (const auto& dish : open->dishes()) {
        addDishItem(dish, QString());
    }
}

void OrderPage::populateMenuItems() {
    dishList_->clear();
    QString query = orderDishSearch_->text().trimmed();
    if (!query.isEmpty()) {
        populateSearchResults(query);
    }
    else if (browse_.openCategory == MenuCatalog::COMBO_CATEGORY &&
        cafe_.menu().categories().findIf([](const Category& c) {
            return c.name() == MenuCatalog::COMBO_CATEGORY;
            }) != nullptr) {
        populateComboList();
    }
    else {
        populateCategoryDishes();
    }
    showDishInfo(browse_.infoDish, browse_.infoIsCombo);
}

void OrderPage::populateCart() {
    const Order& order = cafe_.orders().current();
    if (order.customerPhone().empty()) {
        customerLabel_->setText("Клиент не выбран, скидки нет");
    }
    else {
        customerLabel_->setText(UiUtils::q("Клиент: " + order.customerName() + " (" + order.customerPhone() +
            "), скидка " + std::to_string(order.discountPercent()) + "%"));
    }

    std::vector<CartDisplayRow> displayRows;
    std::map<std::string, std::size_t, std::less<>> comboRowIndex;
    std::map<std::string, std::vector<std::string>, std::less<>> comboDishes;
    for (const auto& line : order.lines()) {
        appendCartLine(order, line, displayRows, comboRowIndex, comboDishes);
    }

    orderTable_->setRowCount(0);
    orderTable_->setRowCount(static_cast<int>(displayRows.size()));
    int row = 0;
    for (CartDisplayRow& item : displayRows) {
        if (item.isCombo && item.quantity > 0) {
            item.unitPrice = item.sum / item.quantity;
        }
        orderTable_->setItem(row, 0, UiUtils::cell(item.title));
        orderTable_->setItem(row, 1, UiUtils::cell(UiUtils::q(formatMoney(item.unitPrice)), true));
        std::string key = item.key;
        int qty = item.quantity;
        if (item.isCombo) {
            orderTable_->setCellWidget(row, 2, UiUtils::stepper(qty,
                [this, key]() { cafe_.orders().removeComboFromOrder(cafe_.menu(), key, 1); },
                [this, key]() { cafe_.orders().addComboToOrder(cafe_.menu(), key, 1); },
                callbacks_));
            orderTable_->setCellWidget(row, 4, UiUtils::rowButtons({
                { "Убрать", [this, key, qty]() { cafe_.orders().removeComboFromOrder(cafe_.menu(), key, qty); }, true, true }
                }, callbacks_));
        }
        else {
            orderTable_->setCellWidget(row, 2, UiUtils::stepper(qty,
                [this, key]() { cafe_.orders().removeFromOrder(cafe_.menu(), key, 1); },
                [this, key]() { cafe_.orders().addToOrder(cafe_.menu(), key, 1); },
                callbacks_));
            orderTable_->setCellWidget(row, 4, UiUtils::rowButtons({
                { "Убрать", [this, key, qty]() { cafe_.orders().removeFromOrder(cafe_.menu(), key, qty); }, true, true }
                }, callbacks_));
        }
        orderTable_->setItem(row, 3, UiUtils::cell(UiUtils::q(formatMoney(item.sum)), true));
        ++row;
    }
    UiUtils::fitActionColumn(orderTable_, 2);
    UiUtils::fitActionColumn(orderTable_, 4);

    if (!commentEdit_->hasFocus()) commentEdit_->setText(UiUtils::q(order.comment()));
    totalLabel_->setText(
        "<span style='font-size:10pt'>Сумма: " + UiUtils::q(formatMoney(order.subtotal())) +
        "&nbsp;&nbsp;&nbsp;&nbsp;Скидка (" + QString::number(order.discountPercent()) + "%): -" +
        UiUtils::q(formatMoney(order.discountAmount())) + "</span><br>" +
        "<span style='font-size:17pt; font-weight:bold; color:" + QString(Theme::accent) + "'>ИТОГО: " +
        UiUtils::q(formatMoney(order.total())) + "</span>");
}

void OrderPage::refresh() {
    const Order& order = cafe_.orders().current();
    bool editing = cafe_.orders().isEditingOrder();
    QString title = order.tableName().empty() ? QString("Быстрый заказ") : UiUtils::q(order.tableName());
    if (editing) title += "  ·  заказ №" + QString::number(order.number()) + " (редактирование)";
    orderTitle_->setText(title);
    precheckButton_->setVisible(!order.tableName().empty());
    precheckButton_->setText(editing ? "Сохранить изменения" : "Пречек");

    populateCategories();
    populateMenuItems();
    populateCart();
}