#include "MenuTab.h"

#include <QBrush>
#include <QCheckBox>
#include <QColor>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <utility>

#include "Cafe.h"
#include "Combo.h"
#include "Exceptions.h"
#include "Menu.h"
#include "MenuCatalog.h"
#include "Theme.h"
#include "Utils.h"

MenuTab::MenuTab(Cafe& cafe, const UiCallbacks& callbacks,
    std::function<void(const std::string&)> onEditCombo, QWidget* parent)
    : QWidget(parent), cafe_(cafe), callbacks_(callbacks), onEditCombo_(std::move(onEditCombo)) {
    buildUi();
}

void MenuTab::buildUi() {
    auto* layout = new QVBoxLayout(this);

    menuNotice_ = new QLabel("Вы вошли как сотрудник: можно ставить блюда в стоп-лист и менять остаток "
        "блюд, которые подаются сразу. Остальное доступно администратору.");
    menuNotice_->setWordWrap(true);
    menuNotice_->setProperty("role", "notice");
    layout->addWidget(menuNotice_);

    auto* body = new QHBoxLayout;

    auto* leftBox = new QGroupBox("Категории");
    auto* leftLayout = new QVBoxLayout(leftBox);
    auto* addRow = new QHBoxLayout;
    menuCategoryEdit_ = new QLineEdit;
    menuCategoryEdit_->setPlaceholderText("Новая категория");
    addCategoryButton_ = new QPushButton("+ Добавить");
    addCategoryButton_->setProperty("primary", true);
    addRow->addWidget(menuCategoryEdit_, 1);
    addRow->addWidget(addCategoryButton_);
    leftLayout->addLayout(addRow);
    menuCategories_ = new QTableWidget;
    UiUtils::setupTable(menuCategories_, { "Категория", "Блюд", "Действия" });
    menuCategories_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    UiUtils::setupActionColumn(menuCategories_, 2);
    leftLayout->addWidget(menuCategories_, 1);

    connect(addCategoryButton_, &QPushButton::clicked, this, [this]() {
        std::string name = menuCategoryEdit_->text().toStdString();
        callbacks_.act([this, name]() {
            cafe_.menu().addCategory(cafe_.staff().isAdmin(), name);
            menuCategory_ = trim(name);
            menuCategoryEdit_->clear();
            });
        });
    connect(menuCategories_, &QTableWidget::cellClicked, this, [this](int row, int) {
        QTableWidgetItem* item = menuCategories_->item(row, 0);
        if (item == nullptr) return;
        std::string name = item->text().toStdString();
        callbacks_.later([this, name]() {
            menuCategory_ = name;
            refresh();
            });
        });

    auto* rightBox = new QGroupBox("Блюда");
    auto* rightLayout = new QVBoxLayout(rightBox);
    auto* titleRow = new QHBoxLayout;
    menuDishesTitle_ = new QLabel;
    menuDishesTitle_->setProperty("role", "heading");
    addDishButton_ = new QPushButton("+ Добавить блюдо");
    addDishButton_->setProperty("primary", true);
    titleRow->addWidget(menuDishesTitle_, 1);
    titleRow->addWidget(addDishButton_);
    rightLayout->addLayout(titleRow);
    menuSearch_ = new QLineEdit;
    menuSearch_->setPlaceholderText("Поиск блюда или комбо по названию (во всех категориях, включая стоп-лист)");
    menuSearch_->setClearButtonEnabled(true);
    rightLayout->addWidget(menuSearch_);
    connect(menuSearch_, &QLineEdit::textChanged, this, [this](const QString&) { refresh(); });
    menuDishes_ = new QTableWidget;
    UiUtils::setupTable(menuDishes_, { "Название", "Категория", "Вес / объём", "Цена", "Остаток", "Стоп-лист", "Состав", "Действия" });
    menuDishes_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    menuDishes_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    UiUtils::setupActionColumn(menuDishes_, 4);
    menuDishes_->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Stretch);
    UiUtils::setupActionColumn(menuDishes_, 7);
    rightLayout->addWidget(menuDishes_, 1);
    connect(addDishButton_, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() { addDishDialog(); });
        });

    body->addWidget(leftBox, 2);
    body->addWidget(rightBox, 5);
    layout->addLayout(body, 1);
}

void MenuTab::resetSelection() {
    menuCategory_.clear();
}

void MenuTab::addDishDialog() {
    if (menuCategory_.empty()) throw ValidationError("Сначала выберите категорию слева");
    if (menuCategory_ == MenuCatalog::COMBO_CATEGORY)
        throw RuleViolationError("Комбо создаются на вкладке «Комбо и аналитика»");
    DishFormData data;
    if (!UiUtils::askDish(this, "Новое блюдо в категории «" + UiUtils::q(menuCategory_) + "»", true, data))
        return;
    cafe_.menu().addDish(cafe_.staff().isAdmin(), menuCategory_,
        Dish(data.name.toStdString(), data.price, split(data.ingredients.toStdString(), ','),
            data.portions, data.amount, data.unit.toStdString(), data.madeToOrder));
}

void MenuTab::editDishDialog(const std::string& dishName) {
    const Dish* dish = cafe_.menu().findDish(dishName);
    if (dish == nullptr) throw NotFoundError("Блюдо «" + dishName + "» не найдено");
    DishFormData data;
    data.name = UiUtils::q(dish->name());
    data.unit = UiUtils::q(dish->unit());
    data.ingredients = UiUtils::q(dish->ingredientsText());
    data.price = dish->price();
    data.portions = dish->portions();
    data.amount = dish->amount();
    data.madeToOrder = dish->isMadeToOrder();
    if (!UiUtils::askDish(this, "Изменить блюдо", false, data)) return;

    Dish updatedTemplate(data.name.toStdString(), data.price,
        split(data.ingredients.toStdString(), ','),
        dish->portions(), data.amount, data.unit.toStdString(), data.madeToOrder);
    cafe_.editDish(dishName, updatedTemplate);
}

void MenuTab::populateCategories(bool admin) {
    menuCategories_->setRowCount(0);
    menuCategories_->setRowCount(static_cast<int>(cafe_.menu().categories().size()));
    int row = 0;
    for (const auto& category : cafe_.menu().categories().all()) {
        std::string name = category.name();
        auto* nameItem = UiUtils::cell(UiUtils::q(name));
        QColor color = UiUtils::categoryColor(cafe_, name);
        nameItem->setBackground(QBrush(color));
        nameItem->setForeground(QBrush(Theme::textOn(color)));
        menuCategories_->setItem(row, 0, nameItem);
        int count = (name == MenuCatalog::COMBO_CATEGORY)
            ? static_cast<int>(cafe_.menu().combos().size())
            : static_cast<int>(category.dishes().size());
        menuCategories_->setItem(row, 1, UiUtils::cell(QString::number(count), true));
        bool canDelete = admin && !(name == MenuCatalog::COMBO_CATEGORY && !cafe_.menu().combos().empty());
        menuCategories_->setCellWidget(row, 2, UiUtils::rowButtons({
            { "Удалить", [this, name]() {
                if (!UiUtils::confirm(this, "Удалить категорию «" + UiUtils::q(name) + "» со всеми блюдами?")) return;
                cafe_.menu().removeCategory(cafe_.staff().isAdmin(), name);
            }, canDelete, true }
            }, callbacks_));
        if (name == menuCategory_) menuCategories_->selectRow(row);
        ++row;
    }
    UiUtils::fitActionColumn(menuCategories_, 2);
}

void MenuTab::collectDishes(const QString& query, const Category* selected,
    std::vector<std::pair<const Category*, const Dish*>>& out) const {
    if (query.isEmpty()) {
        if (selected == nullptr) return;
        for (const auto& dish : selected->dishes()) {
            out.emplace_back(selected, &dish);
        }
        return;
    }
    for (const auto& category : cafe_.menu().categories().all()) {
        for (const auto& dish : category.dishes()) {
            if (UiUtils::q(dish.name()).contains(query, Qt::CaseInsensitive)) {
                out.emplace_back(&category, &dish);
            }
        }
    }
}

void MenuTab::collectMatchingCombos(const QString& query, std::vector<const Combo*>& out) const {
    for (const auto& combo : cafe_.menu().combos().all()) {
        if (query.isEmpty() || UiUtils::q(combo.name()).contains(query, Qt::CaseInsensitive)) {
            out.push_back(&combo);
        }
    }
}

void MenuTab::addDishRow(int row, const Category& category, const Dish& dish, bool admin) {
    std::string name = dish.name();
    menuDishes_->setItem(row, 0, UiUtils::cell(UiUtils::q(name)));
    auto* categoryItem = UiUtils::cell(UiUtils::q(category.name()));
    QColor categoryTone = UiUtils::categoryColor(cafe_, category.name());
    categoryItem->setBackground(QBrush(categoryTone));
    categoryItem->setForeground(QBrush(Theme::textOn(categoryTone)));
    menuDishes_->setItem(row, 1, categoryItem);
    menuDishes_->setItem(row, 2, UiUtils::cell(UiUtils::q(dish.amountText()), true));
    menuDishes_->setItem(row, 3, UiUtils::cell(UiUtils::q(formatMoney(dish.price())), true));

    if (dish.isMadeToOrder()) {
        auto* note = UiUtils::cell("под заказ");
        note->setTextAlignment(Qt::AlignCenter);
        note->setForeground(QBrush(QColor(Theme::textMuted)));
        menuDishes_->setItem(row, 4, note);
    }
    else {
        menuDishes_->setCellWidget(row, 4, UiUtils::stepper(dish.portions(),
            [this, name]() { cafe_.menu().changeDishPortions(name, -1); },
            [this, name]() { cafe_.menu().changeDishPortions(name, +1); },
            callbacks_));
    }

    auto* stopBox = new QWidget;
    auto* stopLayout = new QHBoxLayout(stopBox);
    stopLayout->setContentsMargins(0, 0, 0, 0);
    stopLayout->setAlignment(Qt::AlignCenter);
    auto* stopCheck = new QCheckBox;
    stopCheck->setChecked(dish.isStopped());
    stopLayout->addWidget(stopCheck);
    connect(stopCheck, &QCheckBox::clicked, this, [this, name](bool checked) {
        callbacks_.act([this, name, checked]() { cafe_.menu().setDishStopped(name, checked); });
        });
    menuDishes_->setCellWidget(row, 5, stopBox);

    menuDishes_->setItem(row, 6, UiUtils::cell(UiUtils::q(dish.ingredientsText())));
    menuDishes_->setCellWidget(row, 7, UiUtils::rowButtons({
        { "Изменить", [this, name]() { editDishDialog(name); }, admin },
        { "Удалить", [this, name]() {
            if (!UiUtils::confirm(this, "Удалить блюдо «" + UiUtils::q(name) + "»?")) return;
            cafe_.menu().removeDish(cafe_.staff().isAdmin(), name);
        }, admin, true }
        }, callbacks_));
}

void MenuTab::addComboRow(int row, const Combo& combo, bool admin) {
    std::string name = combo.name();
    menuDishes_->setItem(row, 0, UiUtils::cell(UiUtils::q(name)));
    auto* categoryItem = UiUtils::cell(UiUtils::q(MenuCatalog::COMBO_CATEGORY));
    QColor categoryTone = UiUtils::categoryColor(cafe_, MenuCatalog::COMBO_CATEGORY);
    categoryItem->setBackground(QBrush(categoryTone));
    categoryItem->setForeground(QBrush(Theme::textOn(categoryTone)));
    menuDishes_->setItem(row, 1, categoryItem);
    menuDishes_->setItem(row, 2, UiUtils::cell("набор"));
    menuDishes_->setItem(row, 3, UiUtils::cell(UiUtils::q(formatMoney(cafe_.menu().comboFinalPrice(combo))), true));

    bool available = cafe_.menu().isComboAvailable(combo);
    auto* availItem = UiUtils::cell(available ? QString("доступно") : QString("нет в наличии"));
    availItem->setTextAlignment(Qt::AlignCenter);
    if (!available) availItem->setForeground(QBrush(QColor(Theme::textMuted)));
    menuDishes_->setItem(row, 4, availItem);

    auto* dashItem = UiUtils::cell("-");
    dashItem->setTextAlignment(Qt::AlignCenter);
    menuDishes_->setItem(row, 5, dashItem);

    QString details = UiUtils::q(combo.dishesText() + " (без скидки " +
        formatMoney(cafe_.menu().comboOriginalPrice(combo)) + ", скидка " +
        std::to_string(combo.discountPercent()) + "%)");
    menuDishes_->setItem(row, 6, UiUtils::cell(details));
    menuDishes_->setCellWidget(row, 7, UiUtils::rowButtons({
        { "Изменить", [this, name]() { onEditCombo_(name); }, admin },
        { "Удалить", [this, name]() {
            if (!UiUtils::confirm(this, "Удалить комбо «" + UiUtils::q(name) + "»?")) return;
            cafe_.menu().removeCombo(cafe_.staff().isAdmin(), name);
        }, admin, true }
        }, callbacks_));
}

void MenuTab::populateDishes(bool admin, const Category* selected) {
    QString query = menuSearch_->text().trimmed();
    menuDishes_->setRowCount(0);
    if (query.isEmpty() && selected == nullptr) {
        menuDishesTitle_->setText("Выберите категорию слева");
        UiUtils::fitActionColumn(menuDishes_, 4);
        UiUtils::fitActionColumn(menuDishes_, 7);
        return;
    }

    std::vector<std::pair<const Category*, const Dish*>> foundDishes;
    std::vector<const Combo*> foundCombos;

    if (query.isEmpty() && menuCategory_ == MenuCatalog::COMBO_CATEGORY) {
        collectMatchingCombos(QString(), foundCombos);
        menuDishesTitle_->setText("Категория: Комбо (комбо-наборы)");
    }
    else if (!query.isEmpty()) {
        collectDishes(query, selected, foundDishes);
        collectMatchingCombos(query, foundCombos);
        auto totalFound = static_cast<int>(foundDishes.size() + foundCombos.size());
        menuDishesTitle_->setText("Поиск «" + query + "»: найдено " + QString::number(totalFound));
    }
    else {
        collectDishes(query, selected, foundDishes);
        menuDishesTitle_->setText(UiUtils::q("Категория: " + selected->name()));
    }

    menuDishes_->setRowCount(static_cast<int>(foundDishes.size() + foundCombos.size()));
    int row = 0;
    for (const auto& item : foundDishes) {
        addDishRow(row++, *item.first, *item.second, admin);
    }
    for (const Combo* combo : foundCombos) {
        addComboRow(row++, *combo, admin);
    }
    UiUtils::fitActionColumn(menuDishes_, 4);
    UiUtils::fitActionColumn(menuDishes_, 7);
}

void MenuTab::refresh() {
    bool admin = cafe_.staff().isAdmin();
    menuNotice_->setVisible(!admin);
    menuCategoryEdit_->setEnabled(admin);
    addCategoryButton_->setEnabled(admin);

    const Category* selected = cafe_.menu().categories().findIf(
        [this](const Category& c) { return c.name() == menuCategory_; });
    if (selected == nullptr && !cafe_.menu().categories().empty()) {
        selected = &cafe_.menu().categories().all().front();
        menuCategory_ = selected->name();
    }
    if (selected == nullptr) menuCategory_.clear();
    addDishButton_->setEnabled(admin && menuCategory_ != MenuCatalog::COMBO_CATEGORY);

    populateCategories(admin);
    populateDishes(admin, selected);
}