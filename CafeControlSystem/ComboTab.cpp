#include "ComboTab.h"

#include <QBrush>
#include <QColor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <cstddef>

#include "Cafe.h"
#include "CafeAnalytics.h"
#include "Exceptions.h"
#include "Menu.h"
#include "MenuCatalog.h"
#include "Theme.h"
#include "Utils.h"

namespace {

    QStringList collectMissingDishes(const MenuCatalog& menu, const std::vector<std::string>& dishNames) {
        QStringList missing;
        for (const std::string& dishName : dishNames) {
            if (menu.findDish(dishName) == nullptr) missing << UiUtils::q(dishName);
        }
        return missing;
    }

    void populateComboCandidateList(QListWidget* list, const MenuCatalog& menu,
        const std::vector<std::string>& selectedNames) {
        for (const auto& category : menu.categories().all()) {
            if (category.name() == MenuCatalog::COMBO_CATEGORY) continue;
            for (const auto& dish : category.dishes()) {
                QString itemText = UiUtils::q(dish.name() + "  —  " + formatMoney(dish.price()) +
                    "  (" + category.name() + ")");
                auto* item = new QListWidgetItem(itemText, list);
                item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
                bool checked = std::find(selectedNames.begin(), selectedNames.end(), dish.name()) != selectedNames.end();
                item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
                item->setData(Qt::UserRole, UiUtils::q(dish.name()));
                item->setData(Qt::UserRole + 1, dish.price());
            }
        }
    }

    void filterComboCandidateList(QListWidget* list, const QString& text) {
        QString query = text.trimmed();
        for (int i = 0; i < list->count(); ++i) {
            QListWidgetItem* item = list->item(i);
            bool visible = query.isEmpty() || item->text().contains(query, Qt::CaseInsensitive);
            item->setHidden(!visible);
        }
    }

    void updateComboPriceCard(const QListWidget* list, int discountPercent, QLabel* priceCard) {
        double rawSum = 0.0;
        int count = 0;
        for (int i = 0; i < list->count(); ++i) {
            const QListWidgetItem* item = list->item(i);
            if (item->checkState() == Qt::Checked) {
                rawSum += item->data(Qt::UserRole + 1).toDouble();
                ++count;
            }
        }
        double discounted = std::round(rawSum * (100 - discountPercent)) / 100.0;
        priceCard->setText(
            "<span style='font-size:10pt'>Выбрано блюд: " + QString::number(count) +
            "&nbsp;&nbsp;&nbsp;&nbsp;Первоначальная стоимость: " + UiUtils::q(formatMoney(rawSum)) +
            "&nbsp;&nbsp;&nbsp;&nbsp;Скидка: " + QString::number(discountPercent) + "%</span><br>" +
            "<span style='font-size:14pt; font-weight:bold; color:" + QString(Theme::accent) +
            "'>Итоговая стоимость комбо: " + UiUtils::q(formatMoney(discounted)) + "</span>");
    }

    std::vector<std::string> collectCheckedDishes(const QListWidget* list) {
        std::vector<std::string> selected;
        for (int i = 0; i < list->count(); ++i) {
            const QListWidgetItem* item = list->item(i);
            if (item->checkState() == Qt::Checked) {
                selected.push_back(item->data(Qt::UserRole).toString().toStdString());
            }
        }
        return selected;
    }

}

ComboTab::ComboTab(Cafe& cafe, const UiCallbacks& callbacks, QWidget* parent)
    : QWidget(parent), cafe_(cafe), callbacks_(callbacks) {
    buildUi();
}

void ComboTab::buildUi() {
    auto* layout = new QVBoxLayout(this);

    comboNotice_ = new QLabel("Вы вошли как сотрудник: аналитика и список комбо доступны для просмотра. "
        "Создавать, изменять и удалять комбо может только администратор.");
    comboNotice_->setWordWrap(true);
    comboNotice_->setProperty("role", "notice");
    layout->addWidget(comboNotice_);

    auto* statsBox = new QGroupBox("Общая статистика");
    auto* statsLayout = new QVBoxLayout(statsBox);
    comboSummary_ = new QLabel;
    comboSummary_->setProperty("role", "summary");
    statsLayout->addWidget(comboSummary_);
    layout->addWidget(statsBox);

    auto* mainSplitter = new QSplitter;

    auto* popBox = new QGroupBox("Популярность блюд");
    auto* popLayout = new QVBoxLayout(popBox);
    dishPopularityHint_ = new QLabel("Нажмите на блюдо, чтобы увидеть подробную статистику.");
    dishPopularityHint_->setWordWrap(true);
    dishPopularityEmpty_ = new QLabel("История завершённых заказов пока пуста. Когда появятся оплаченные чеки, "
        "здесь появится список продававшихся блюд.");
    dishPopularityEmpty_->setWordWrap(true);
    dishPopularityEmpty_->setProperty("role", "info");
    dishPopularityList_ = new QListWidget;
    dishPopularityList_->setStyleSheet("QListWidget::item { padding: 8px; }");
    popLayout->addWidget(dishPopularityHint_);
    popLayout->addWidget(dishPopularityEmpty_);
    popLayout->addWidget(dishPopularityList_, 1);
    mainSplitter->addWidget(popBox);

    connect(dishPopularityList_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        if (item == nullptr) return;
        std::string dishName = item->data(Qt::UserRole).toString().toStdString();
        callbacks_.later([this, dishName]() { showDishPopularityInfo(dishName); });
        });

    auto* rightSplitter = new QSplitter(Qt::Vertical);

    auto* suggestBox = new QGroupBox("Предлагаемые комбо (сочетания из 2–3 блюд)");
    auto* suggestLayout = new QVBoxLayout(suggestBox);
    comboSuggestionsHint_ = new QLabel("Нажмите на строку с сочетанием, чтобы открыть подробную информацию и частоту совместных покупок.");
    comboSuggestionsHint_->setWordWrap(true);
    suggestLayout->addWidget(comboSuggestionsHint_);
    comboSuggestionsEmpty_ = new QLabel;
    comboSuggestionsEmpty_->setWordWrap(true);
    comboSuggestionsEmpty_->setProperty("role", "info");
    comboSuggestionsTable_ = new QTableWidget;
    UiUtils::setupTable(comboSuggestionsTable_, { "Блюда", "Чеков", "Популярность", "Действия" });
    comboSuggestionsTable_->setWordWrap(true);
    comboSuggestionsTable_->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    comboSuggestionsTable_->verticalHeader()->setMinimumSectionSize(48);
    comboSuggestionsTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    comboSuggestionsTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    comboSuggestionsTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    UiUtils::setupActionColumn(comboSuggestionsTable_, 3);
    suggestLayout->addWidget(comboSuggestionsEmpty_);
    suggestLayout->addWidget(comboSuggestionsTable_, 1);
    rightSplitter->addWidget(suggestBox);

    connect(comboSuggestionsTable_, &QTableWidget::cellClicked, this, [this](int row, int column) {
        if (column == 3) return;
        callbacks_.later([this, row]() { showSuggestionInfo(row); });
        });

    auto* savedBox = new QGroupBox("Сохранённые комбо");
    auto* savedLayout = new QVBoxLayout(savedBox);
    auto* savedTop = new QHBoxLayout;
    savedTop->addWidget(new QLabel("Наборы сохраняются в категорию «Комбо» и доступны при оформлении заказа."), 1);
    addComboButton_ = new QPushButton("+ Создать комбо");
    addComboButton_->setProperty("primary", true);
    savedTop->addWidget(addComboButton_);
    savedLayout->addLayout(savedTop);
    connect(addComboButton_, &QPushButton::clicked, this, [this]() {
        callbacks_.act([this]() { createComboDialog(); });
        });

    savedCombosEmpty_ = new QLabel("Сохранённых комбо-наборов пока нет. Создайте набор из рекомендаций выше или кнопкой «+ Создать комбо».");
    savedCombosEmpty_->setWordWrap(true);
    savedCombosEmpty_->setProperty("role", "info");
    savedCombosTable_ = new QTableWidget;
    UiUtils::setupTable(savedCombosTable_, { "Название", "Состав", "Без скидки", "Скидка", "Со скидки", "Действия" });
    savedCombosTable_->setHorizontalHeaderLabels({ "Название", "Состав", "Без скидки", "Скидка", "Со скидкой", "Действия" });
    savedCombosTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    savedCombosTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    savedCombosTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    UiUtils::setupActionColumn(savedCombosTable_, 5);
    savedLayout->addWidget(savedCombosEmpty_);
    savedLayout->addWidget(savedCombosTable_, 1);
    rightSplitter->addWidget(savedBox);

    rightSplitter->setStretchFactor(0, 3);
    rightSplitter->setStretchFactor(1, 2);
    mainSplitter->addWidget(rightSplitter);
    mainSplitter->setStretchFactor(0, 1);
    mainSplitter->setStretchFactor(1, 3);
    layout->addWidget(mainSplitter, 1);
}

void ComboTab::showDishPopularityInfo(const std::string& dishName) const {
    const DishPopularity* found = nullptr;
    for (const DishPopularity& stat : lastAnalysis_.dishPopularity) {
        if (stat.dishName == dishName) {
            found = &stat;
            break;
        }
    }
    if (found == nullptr) return;

    double share = lastAnalysis_.analyzedReceipts > 0
        ? (100.0 * found->receiptCount / lastAnalysis_.analyzedReceipts)
        : 0.0;

    QString text = "Блюдо: " + UiUtils::q(found->dishName) + "\n";
    text += "Продано порций: " + QString::number(found->portionsSold) + "\n";
    text += "Чеков с этим блюдом: " + QString::number(found->receiptCount) +
        " из " + QString::number(lastAnalysis_.analyzedReceipts) +
        " (" + QString::number(share, 'f', 0) + "% всех чеков)\n";

    const Dish* menuDish = cafe_.menu().findDish(dishName);
    if (menuDish != nullptr) {
        text += "Текущая цена в меню: " + UiUtils::q(formatMoney(menuDish->price()));
        if (menuDish->isStopped()) text += " (в стоп-листе)";
        text += "\n";
    }
    else {
        text += "Статус в меню: удалено из текущего меню\n";
    }

    QStringList pairs;
    for (const ComboSuggestion& s : lastAnalysis_.suggestions) {
        if (std::find(s.dishNames.begin(), s.dishNames.end(), dishName) != s.dishNames.end()) {
            pairs << "  • " + UiUtils::q(s.dishesText()) + " (" + QString::number(s.coPurchaseCount) + " чек.)";
            if (pairs.size() >= 4) break;
        }
    }
    if (!pairs.isEmpty()) {
        text += "\nЧасто заказывают в сочетании:\n" + pairs.join("\n");
    }

    QMessageBox::information(const_cast<ComboTab*>(this), UiUtils::q("Статистика блюда «" + dishName + "»"), text);
}

void ComboTab::showSuggestionInfo(int index) const {
    if (index < 0 || index >= static_cast<int>(lastAnalysis_.suggestions.size())) return;
    const ComboSuggestion& s = lastAnalysis_.suggestions[static_cast<std::size_t>(index)];

    double rawSum = 0.0;
    bool allExist = true;
    QStringList dishLines;
    for (const std::string& dishName : s.dishNames) {
        const Dish* dish = cafe_.menu().findDish(dishName);
        if (dish != nullptr) {
            rawSum += dish->price();
            dishLines << "  • " + UiUtils::q(dishName) + " — " + UiUtils::q(formatMoney(dish->price()));
        }
        else {
            allExist = false;
            dishLines << "  • " + UiUtils::q(dishName) + " — нет в текущем меню";
        }
    }

    double shareAll = lastAnalysis_.analyzedReceipts > 0
        ? (100.0 * s.coPurchaseCount / lastAnalysis_.analyzedReceipts)
        : 0.0;

    QString text;
    text += "Размер набора: " + QString::number(static_cast<int>(s.dishNames.size())) + " блюда\n";
    text += "Состав:\n" + dishLines.join("\n") + "\n";
    if (allExist) {
        text += "Сумма по текущим ценам (без скидки): " + UiUtils::q(formatMoney(rawSum)) + "\n";
    }
    text += "\nСовместных покупок: " + QString::number(s.coPurchaseCount) +
        " из " + QString::number(lastAnalysis_.analyzedReceipts) +
        " чеков (" + QString::number(shareAll, 'f', 0) + "% всех чеков)\n";
    text += "Популярность сочетания: " + UiUtils::q(s.popularityLabel) + "\n";

    text += "\nЧастота совместной покупки по каждому блюду:\n";
    for (const auto& freq : s.dishFrequencies) {
        text += "  • в " + QString::number(freq.second, 'f', 0) +
            "% чеков, где брали «" + UiUtils::q(freq.first) + "»\n";
    }

    QMessageBox::information(const_cast<ComboTab*>(this), "Подробнее о предлагаемом комбо", text);
}

bool ComboTab::askCombo(const QString& title, QString& name,
    std::vector<std::string>& dishNames, int& discountPercent) {
    QDialog dialog(this);
    dialog.setWindowTitle(title);
    dialog.setMinimumWidth(560);
    dialog.setMinimumHeight(540);

    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);

    auto* nameRow = new QHBoxLayout;
    auto* nameLabel = new QLabel("Название комбо:", &dialog);
    nameLabel->setMinimumWidth(130);
    auto* nameEdit = new QLineEdit(name, &dialog);
    nameEdit->setPlaceholderText("Введите название комбо, например: Ланч с Цезарем");
    nameEdit->setMinimumHeight(30);
    nameRow->addWidget(nameLabel);
    nameRow->addWidget(nameEdit, 1);
    layout->addLayout(nameRow);

    auto* discountRow = new QHBoxLayout;
    auto* discountLabel = new QLabel("Скидка (%):", &dialog);
    discountLabel->setMinimumWidth(130);
    auto* discountBox = new QSpinBox(&dialog);
    discountBox->setRange(0, 99);
    discountBox->setSuffix("%");
    discountBox->setValue(discountPercent);
    discountBox->setMinimumHeight(30);
    discountBox->setMinimumWidth(100);
    discountRow->addWidget(discountLabel);
    discountRow->addWidget(discountBox);
    discountRow->addStretch(1);
    layout->addLayout(discountRow);

    QStringList missing = collectMissingDishes(cafe_.menu(), dishNames);
    if (!missing.isEmpty()) {
        auto* warn = new QLabel("Блюда отсутствуют в текущем меню и не включены: " + missing.join(", "));
        warn->setWordWrap(true);
        warn->setProperty("role", "warning");
        layout->addWidget(warn);
    }

    auto* filterEdit = new QLineEdit(&dialog);
    filterEdit->setPlaceholderText("Быстрый поиск блюда для состава...");
    filterEdit->setClearButtonEnabled(true);
    layout->addWidget(new QLabel("Состав комбо (отметьте минимум 2 блюда, цены актуальные):"));
    layout->addWidget(filterEdit);

    auto* dishesList = new QListWidget(&dialog);
    populateComboCandidateList(dishesList, cafe_.menu(), dishNames);
    layout->addWidget(dishesList, 1);
    connect(filterEdit, &QLineEdit::textChanged, &dialog, [dishesList](const QString& text) {
        filterComboCandidateList(dishesList, text);
        });

    auto* priceCard = new QLabel(&dialog);
    priceCard->setProperty("role", "totalCard");
    priceCard->setTextFormat(Qt::RichText);
    layout->addWidget(priceCard);

    updateComboPriceCard(dishesList, discountBox->value(), priceCard);
    connect(dishesList, &QListWidget::itemChanged, &dialog, [dishesList, discountBox, priceCard](QListWidgetItem*) {
        updateComboPriceCard(dishesList, discountBox->value(), priceCard);
        });
    connect(discountBox, qOverload<int>(&QSpinBox::valueChanged), &dialog, [dishesList, priceCard](int val) {
        updateComboPriceCard(dishesList, val, priceCard);
        });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Сохранить комбо");
    buttons->button(QDialogButtonBox::Ok)->setProperty("primary", true);
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    layout->addWidget(buttons);

    nameEdit->setFocus();
    nameEdit->selectAll();

    std::vector<std::string> selected;
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&dialog, nameEdit, dishesList, &selected]() {
        if (nameEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(&dialog, "Некорректные данные", "Укажите название комбо.");
            return;
        }
        selected = collectCheckedDishes(dishesList);
        if (selected.size() < 2) {
            QMessageBox::warning(&dialog, "Недостаточно блюд", "Выберите не менее 2 блюд для комбо.");
            return;
        }
        dialog.accept();
        });
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted) return false;
    name = nameEdit->text();
    dishNames = selected;
    discountPercent = discountBox->value();
    return true;
}

void ComboTab::createComboDialog(const std::vector<std::string>& initialDishes,
    const QString& suggestedName) {
    if (!cafe_.staff().isAdmin())
        throw AccessDeniedError("Создавать комбо может только администратор");

    QString baseName = suggestedName.isEmpty()
        ? "Комбо " + QString::number(static_cast<int>(cafe_.menu().combos().size()) + 1)
        : suggestedName;
    QString name = baseName;
    int suffix = 2;
    while (cafe_.menu().findCombo(name.toStdString()) != nullptr) {
        name = baseName + " (" + QString::number(suffix++) + ")";
    }

    std::vector<std::string> dishNames = initialDishes;
    int discount = 10;
    if (!askCombo("Создание комбо-набора", name, dishNames, discount)) return;
    cafe_.menu().addCombo(cafe_.staff().isAdmin(), Combo(name.toStdString(), dishNames, discount));
}

void ComboTab::editComboDialog(const std::string& comboName) {
    if (!cafe_.staff().isAdmin())
        throw AccessDeniedError("Изменять комбо может только администратор");

    const Combo* existing = cafe_.menu().findCombo(comboName);
    if (existing == nullptr) throw NotFoundError("Комбо «" + comboName + "» не найдено");
    QString name = UiUtils::q(existing->name());
    std::vector<std::string> dishNames = existing->dishNames();
    int discount = existing->discountPercent();
    if (!askCombo("Редактирование комбо", name, dishNames, discount)) return;
    cafe_.menu().editCombo(cafe_.staff().isAdmin(), comboName,
        Combo(name.toStdString(), dishNames, discount));
}

void ComboTab::populatePopularityList() {
    bool hasDishes = !lastAnalysis_.dishPopularity.empty();
    dishPopularityHint_->setVisible(hasDishes);
    dishPopularityEmpty_->setVisible(!hasDishes);
    dishPopularityList_->setVisible(hasDishes);
    dishPopularityList_->clear();
    for (const DishPopularity& item : lastAnalysis_.dishPopularity) {
        auto* listItem = new QListWidgetItem(UiUtils::q(item.dishName), dishPopularityList_);
        listItem->setData(Qt::UserRole, UiUtils::q(item.dishName));
    }
}

void ComboTab::populateComboSuggestions(bool admin) {
    bool hasSuggestions = !lastAnalysis_.suggestions.empty();
    comboSuggestionsHint_->setVisible(hasSuggestions);
    comboSuggestionsEmpty_->setVisible(!hasSuggestions);
    comboSuggestionsTable_->setVisible(hasSuggestions);
    comboSuggestionsTable_->setRowCount(0);
    if (!hasSuggestions) {
        comboSuggestionsEmpty_->setText(
            lastAnalysis_.analyzedReceipts == 0
            ? "Недостаточно данных: история завершённых чеков пока пуста."
            : "Пока не найдено сочетаний из 2–3 блюд, которые встречались вместе хотя бы в 2 завершённых чеках.");
        return;
    }

    comboSuggestionsTable_->setRowCount(static_cast<int>(lastAnalysis_.suggestions.size()));
    int row = 0;
    for (const ComboSuggestion& s : lastAnalysis_.suggestions) {
        comboSuggestionsTable_->setItem(row, 0, UiUtils::cell(UiUtils::q(s.dishesText())));
        comboSuggestionsTable_->setItem(row, 1, UiUtils::cell(QString::number(s.coPurchaseCount), true));

        auto* popItem = UiUtils::cell(UiUtils::q(s.popularityLabel));
        popItem->setTextAlignment(Qt::AlignCenter);
        if (s.popularityLabel == "Высокая") {
            popItem->setBackground(QBrush(QColor(Theme::successBg)));
            popItem->setForeground(QBrush(QColor(Theme::success)));
        }
        else if (s.popularityLabel == "Средняя") {
            popItem->setBackground(QBrush(QColor(Theme::warningBg)));
            popItem->setForeground(QBrush(QColor(Theme::warning)));
        }
        comboSuggestionsTable_->setItem(row, 2, popItem);

        std::vector<std::string> dishes = s.dishNames;
        QString suggestedName = "Комбо: " + UiUtils::q(s.dishesText());
        comboSuggestionsTable_->setCellWidget(row, 3, UiUtils::rowButtons({
            { "Создать комбо", [this, dishes, suggestedName]() {
                createComboDialog(dishes, suggestedName);
            }, admin, false, true }
            }, callbacks_));
        ++row;
    }
    comboSuggestionsTable_->resizeColumnToContents(1);
    comboSuggestionsTable_->resizeColumnToContents(2);
    UiUtils::fitActionColumn(comboSuggestionsTable_, 3);
}

void ComboTab::populateSavedCombos(bool admin) {
    bool hasSaved = !cafe_.menu().combos().empty();
    savedCombosEmpty_->setVisible(!hasSaved);
    savedCombosTable_->setVisible(hasSaved);
    savedCombosTable_->setRowCount(0);
    if (!hasSaved) return;

    savedCombosTable_->setRowCount(static_cast<int>(cafe_.menu().combos().size()));
    int row = 0;
    for (const Combo& combo : cafe_.menu().combos().all()) {
        std::string name = combo.name();
        double orig = cafe_.menu().comboOriginalPrice(combo);
        double fin = cafe_.menu().comboFinalPrice(combo);
        savedCombosTable_->setItem(row, 0, UiUtils::cell(UiUtils::q(name)));
        savedCombosTable_->setItem(row, 1, UiUtils::cell(UiUtils::q(combo.dishesText())));
        savedCombosTable_->setItem(row, 2, UiUtils::cell(UiUtils::q(formatMoney(orig)), true));
        savedCombosTable_->setItem(row, 3, UiUtils::cell(QString::number(combo.discountPercent()) + "%", true));
        savedCombosTable_->setItem(row, 4, UiUtils::cell(UiUtils::q(formatMoney(fin)), true));
        savedCombosTable_->setCellWidget(row, 5, UiUtils::rowButtons({
            { "Изменить", [this, name]() { editComboDialog(name); }, admin },
            { "Удалить", [this, name]() {
                if (!UiUtils::confirm(this, "Удалить комбо «" + UiUtils::q(name) + "»?")) return;
                cafe_.menu().removeCombo(cafe_.staff().isAdmin(), name);
            }, admin, true }
            }, callbacks_));
        ++row;
    }
    UiUtils::fitActionColumn(savedCombosTable_, 5);
}

void ComboTab::refresh() {
    bool admin = cafe_.staff().isAdmin();
    comboNotice_->setVisible(!admin);
    addComboButton_->setEnabled(admin);

    lastAnalysis_ = CafeAnalytics::analyzeSales(cafe_, 2);
    comboSummary_->setText(
        "Проанализировано завершённых чеков: " + QString::number(lastAnalysis_.analyzedReceipts) +
        "     Блюд участвовало в продажах: " + QString::number(lastAnalysis_.participatingDishes) +
        "     Найдено сочетаний (от 2 чеков): " + QString::number(lastAnalysis_.foundCombinations));

    populatePopularityList();
    populateComboSuggestions(admin);
    populateSavedCombos(admin);
}