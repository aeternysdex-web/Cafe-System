#include "MainWindow.h"

#include <QAction>
#include <QBrush>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDataStream>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFont>
#include <QFontMetrics>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMap>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariant>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <memory>

#include "Combo.h"
#include "Logger.h"
#include "Storage.h"
#include "Theme.h"
#include "Utils.h"

namespace {

    QString q(const std::string& s) { return QString::fromStdString(s); }

    std::filesystem::path toPath(const QString& s) {
        return std::filesystem::path(s.toStdWString());
    }

    bool confirm(QWidget* parent, const QString& text) {
        return QMessageBox::question(parent, "Подтверждение", text) == QMessageBox::Yes;
    }

    void setupTable(QTableWidget* t, const QStringList& headers) {
        t->setColumnCount(headers.size());
        t->setHorizontalHeaderLabels(headers);
        t->setSelectionBehavior(QAbstractItemView::SelectRows);
        t->setSelectionMode(QAbstractItemView::SingleSelection);
        t->setEditTriggers(QAbstractItemView::NoEditTriggers);
        t->verticalHeader()->setVisible(false);
        t->verticalHeader()->setDefaultSectionSize(48);
        t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        t->setAlternatingRowColors(true);
    }

    void setupActionColumn(QTableWidget* t, int column) {
        t->horizontalHeader()->setSectionResizeMode(column, QHeaderView::Fixed);
    }

    void fitActionColumn(QTableWidget* t, int column) {
        QHeaderView* header = t->horizontalHeader();
        QFont headerFont = header->font();
        headerFont.setBold(true);
        QFontMetrics headerFm(headerFont);
        QString headerText = t->horizontalHeaderItem(column)
            ? t->horizontalHeaderItem(column)->text()
            : QString();
        int needed = headerText.isEmpty() ? 0 : (headerFm.horizontalAdvance(headerText) + 26);

        QFontMetrics cellFm(t->font());
        for (int r = 0; r < t->rowCount(); ++r) {
            if (QWidget* w = t->cellWidget(r, column)) {
                needed = std::max(needed, w->sizeHint().width() + 4);
            }
            else if (QTableWidgetItem* item = t->item(r, column)) {
                needed = std::max(needed, cellFm.horizontalAdvance(item->text()) + 24);
            }
        }
        header->setSectionResizeMode(column, QHeaderView::Fixed);
        t->setColumnWidth(column, needed);
    }

    void prepareForm(QDialog& dialog, QFormLayout* form, int minWidth) {
        dialog.setMinimumWidth(minWidth);
        form->setRowWrapPolicy(QFormLayout::DontWrapRows);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        form->setHorizontalSpacing(14);
        form->setVerticalSpacing(10);
        form->setContentsMargins(18, 18, 18, 14);
    }

    QTableWidgetItem* cell(const QString& text, bool alignRight = false) {
        auto* item = new QTableWidgetItem(text);
        if (alignRight) item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        return item;
    }

    class RowBox : public QWidget {
    public:
        using QWidget::QWidget;
        QSize sizeHint() const override {
            QSize s = layout() ? layout()->minimumSize() : QWidget::sizeHint();
            return s.expandedTo(minimumSize());
        }
        QSize minimumSizeHint() const override {
            return sizeHint();
        }
    };

    QString itemMimeType() {
        return QStringLiteral("application/x-qabstractitemmodeldatalist");
    }

    struct DroppedMenuItem {
        QString name;
        bool isCombo = false;
    };

    DroppedMenuItem dishFromMime(const QMimeData* data) {
        QByteArray encoded = data->data(itemMimeType());
        QDataStream stream(&encoded, QIODevice::ReadOnly);
        while (!stream.atEnd()) {
            int row = 0;
            int column = 0;
            QMap<int, QVariant> roles;
            stream >> row >> column >> roles;
            QString name = roles.value(Qt::UserRole).toString();
            if (!name.isEmpty()) {
                return { name, roles.value(Qt::UserRole + 1).toBool() };
            }
        }
        return {};
    }

    struct CartDisplayRow {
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
            displayRows.push_back({
                false,
                line.dishName(),
                q(line.dishName()),
                line.price(),
                line.quantity(),
                line.sum()
                });
            return;
        }
        const std::string& combo = line.comboName();
        auto it = comboRowIndex.find(combo);
        if (it == comboRowIndex.end()) {
            comboRowIndex[combo] = displayRows.size();
            comboDishes[combo].push_back(line.dishName());
            displayRows.push_back({
                true,
                combo,
                q("Комбо «" + combo + "»\nСостав: " + line.dishName()),
                0.0,
                order.comboQuantity(combo),
                line.sum()
                });
            return;
        }
        CartDisplayRow& existing = displayRows[it->second];
        existing.sum += line.sum();
        auto& dishes = comboDishes[combo];
        if (std::find(dishes.begin(), dishes.end(), line.dishName()) == dishes.end()) {
            dishes.push_back(line.dishName());
            existing.title += q(", " + line.dishName());
        }
    }

    bool askDish(QWidget* parent, const QString& title, bool isNew, QString& name, double& price,
        int& portions, int& amount, QString& unit, bool& madeToOrder, QString& ingredients) {
        QDialog dialog(parent);
        dialog.setWindowTitle(title);
        auto* form = new QFormLayout(&dialog);
        prepareForm(dialog, form, 520);

        auto* nameEdit = new QLineEdit(name, &dialog);

        auto* priceEdit = new QLineEdit(QString::number(price, 'f', 2), &dialog);
        priceEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{1,6}([.,][0-9]{1,2})?"), priceEdit));

        auto* amountEdit = new QLineEdit(QString::number(amount), &dialog);
        amountEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{1,4}"), amountEdit));
        auto* unitBox = new QComboBox(&dialog);
        unitBox->addItem("г");
        unitBox->addItem("мл");
        unitBox->setCurrentText(unit);
        unitBox->setMinimumWidth(90);
        auto* amountRow = new QHBoxLayout;
        amountRow->addWidget(amountEdit, 1);
        amountRow->addWidget(unitBox);

        auto* madeBox = new QCheckBox("Готовится под заказ (остаток не ведётся)", &dialog);
        madeBox->setChecked(madeToOrder);

        QLineEdit* portionsEdit = nullptr;
        if (isNew) {
            portionsEdit = new QLineEdit(QString::number(portions), &dialog);
            portionsEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{1,4}"), portionsEdit));
            portionsEdit->setEnabled(!madeToOrder);
            QObject::connect(madeBox, &QCheckBox::toggled, portionsEdit, [portionsEdit](bool checked) {
                portionsEdit->setEnabled(!checked);
                });
        }

        auto* ingredientsEdit = new QLineEdit(ingredients, &dialog);
        ingredientsEdit->setPlaceholderText("через запятую: мука, соль, вода");

        form->addRow("Название:", nameEdit);
        form->addRow("Цена:", priceEdit);
        form->addRow("Вес / объём:", amountRow);
        form->addRow("", madeBox);
        if (portionsEdit != nullptr) form->addRow("Остаток порций:", portionsEdit);
        form->addRow("Состав:", ingredientsEdit);

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        buttons->button(QDialogButtonBox::Ok)->setText("Сохранить");
        buttons->button(QDialogButtonBox::Ok)->setProperty("primary", true);
        buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
        form->addRow(buttons);

        double parsedPrice = 0.0;
        int parsedAmount = 0;
        int parsedPortions = 0;
        QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog,
            [&dialog, priceEdit, amountEdit, portionsEdit, &parsedPrice, &parsedAmount, &parsedPortions]() {
                QString priceText = priceEdit->text().trimmed();
                priceText.replace(',', '.');
                bool priceOk = false;
                parsedPrice = priceText.toDouble(&priceOk);
                bool amountOk = true;
                parsedAmount = amountEdit->text().isEmpty() ? 0 : amountEdit->text().toInt(&amountOk);
                bool portionsOk = true;
                if (portionsEdit != nullptr) {
                    parsedPortions = portionsEdit->text().isEmpty() ? 0 : portionsEdit->text().toInt(&portionsOk);
                }
                if (!priceOk || !amountOk || !portionsOk) {
                    QMessageBox::warning(&dialog, "Некорректные данные", "Проверьте цену, вес и остаток: нужны числа.");
                    return;
                }
                dialog.accept();
            });
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return false;
        name = nameEdit->text();
        price = parsedPrice;
        amount = parsedAmount;
        unit = unitBox->currentText();
        madeToOrder = madeBox->isChecked();
        if (isNew) portions = madeToOrder ? 0 : parsedPortions;
        ingredients = ingredientsEdit->text();
        return true;
    }

    constexpr int kTablesScreen = 0;
    constexpr int kOrderScreen = 1;
    constexpr int kSettingsScreen = 2;

    constexpr int kMenuTab = 0;
    constexpr int kStaffTab = 1;
    constexpr int kCustomersTab = 2;
    constexpr int kTablesTab = 3;
    constexpr int kOrdersTab = 4;
    constexpr int kComboTab = 5;

    QFrame* makeTopBar(QPushButton*& backButton, QLabel*& title, const QString& titleText) {
        auto* bar = new QFrame;
        bar->setObjectName("topBar");
        auto* layout = new QHBoxLayout(bar);
        backButton = new QPushButton("←");
        backButton->setProperty("back", true);
        title = new QLabel(titleText);
        title->setProperty("role", "title");
        layout->addWidget(backButton);
        layout->addWidget(title, 1);
        return bar;
    }

}

class OrderTable : public QTableWidget {
public:
    std::function<void(const QString&, bool)> onItemDropped;

    explicit OrderTable(QWidget* parent = nullptr) : QTableWidget(parent) {
        setAcceptDrops(true);
        viewport()->setAcceptDrops(true);
        setDragDropMode(QAbstractItemView::DropOnly);
    }

protected:
    void dragEnterEvent(QDragEnterEvent* event) override {
        if (event->mimeData()->hasFormat(itemMimeType())) event->acceptProposedAction();
        else event->ignore();
    }
    void dragMoveEvent(QDragMoveEvent* event) override {
        if (event->mimeData()->hasFormat(itemMimeType())) event->acceptProposedAction();
        else event->ignore();
    }
    void dropEvent(QDropEvent* event) override {
        DroppedMenuItem dropped = dishFromMime(event->mimeData());
        if (dropped.name.isEmpty()) {
            event->ignore();
            return;
        }
        event->setDropAction(Qt::CopyAction);
        event->accept();
        if (onItemDropped) onItemDropped(dropped.name, dropped.isCombo);
    }
};

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), dataPath_("cafe_data.txt") {
    setWindowTitle("Система управления кафе");

    screens_ = new QStackedWidget;
    screens_->addWidget(buildTablesPage());
    screens_->addWidget(buildOrderPage());
    screens_->addWidget(buildSettingsPage());
    setCentralWidget(screens_);
    buildFileMenu();

    std::error_code error;
    if (std::filesystem::exists(dataPath_, error)) {
        try {
            DataStorage::load(cafe_, dataPath_);
        }
        catch (const CafeError& e) {
            Logger::write(std::string("Ошибка загрузки при запуске: ") + e.what());
            QMessageBox::warning(this, "Не удалось загрузить данные",
                q(e.what()) + "\n\nЗапущен демонстрационный набор данных.");
        }
    }
    selectFirstRegularEmployee();
    Logger::write("Программа запущена");
    refreshAll();
}

QColor MainWindow::categoryColor(const std::string& categoryName) const {
    const Category* category = cafe_.categories().findIf(
        [&categoryName](const Category& c) { return c.name() == categoryName; });
    int idx = (category != nullptr && category->colorIndex() >= 0) ? category->colorIndex() : 0;
    return QColor(Theme::categoryPalette[idx % Theme::categoryPaletteSize]);
}

void MainWindow::selectFirstRegularEmployee() {
    for (const auto& employee : cafe_.staff().all()) {
        if (!employee->isAdmin()) {
            try {
                cafe_.selectEmployee(employee->phone());
            }
            catch (const CafeError&) {
            }
            return;
        }
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    try {
        DataStorage::save(cafe_, dataPath_);
        Logger::write("Данные сохранены при выходе");
    }
    catch (const CafeError& e) {
        QMessageBox::warning(this, "Не удалось сохранить данные", q(e.what()));
    }
    event->accept();
}

void MainWindow::buildFileMenu() {
    QMenu* menu = menuBar()->addMenu("Файл");

    QAction* save = menu->addAction("Сохранить данные");
    save->setShortcut(QKeySequence("Ctrl+S"));
    connect(save, &QAction::triggered, this, [this]() {
        act([this]() {
            saveData(dataPath_);
            QMessageBox::information(this, "Сохранено", "Данные сохранены в файл cafe_data.txt");
            });
        });

    QAction* saveAs = menu->addAction("Сохранить данные как...");
    connect(saveAs, &QAction::triggered, this, [this]() {
        act([this]() {
            QString file = QFileDialog::getSaveFileName(this, "Сохранить данные", "cafe_data.txt",
                "Текстовые файлы (*.txt)");
            if (file.isEmpty()) return;
            saveData(toPath(file));
            QMessageBox::information(this, "Сохранено", "Данные сохранены в файл:\n" + file);
            });
        });

    QAction* load = menu->addAction("Загрузить данные...");
    connect(load, &QAction::triggered, this, [this]() {
        act([this]() {
            QString file = QFileDialog::getOpenFileName(this, "Загрузить данные", "cafe_data.txt",
                "Текстовые файлы (*.txt)");
            if (file.isEmpty()) return;
            if (!confirm(this, "Текущие данные будут заменены данными из файла. Продолжить?")) return;
            loadData(toPath(file));
            QMessageBox::information(this, "Загружено", "Данные загружены из файла:\n" + file);
            });
        });

    menu->addSeparator();
    QAction* quit = menu->addAction("Выход");
    connect(quit, &QAction::triggered, this, [this]() { close(); });
}

void MainWindow::saveData(const std::filesystem::path& path) {
    DataStorage::save(cafe_, path);
    Logger::write("Данные сохранены в файл");
}

void MainWindow::loadData(const std::filesystem::path& path) {
    DataStorage::load(cafe_, path);
    openCategory_.clear();
    menuCategory_.clear();
    infoDish_.clear();
    infoIsCombo_ = false;
    if (orderDishSearch_ != nullptr) {
        orderDishSearch_->blockSignals(true);
        orderDishSearch_->clear();
        orderDishSearch_->blockSignals(false);
    }
    screens_->setCurrentIndex(kTablesScreen);
    selectFirstRegularEmployee();
}

template <typename Action>
bool MainWindow::run(const Action& action) {
    bool ok = false;
    try {
        action();
        ok = true;
    }
    catch (const AccessDeniedError& e) {
        Logger::write(std::string("Нет доступа: ") + e.what());
        QMessageBox::warning(this, "Нет доступа", q(e.what()));
    }
    catch (const RuleViolationError& e) {
        Logger::write(std::string("Нарушено правило: ") + e.what());
        QMessageBox::warning(this, "Так сделать нельзя", q(e.what()));
    }
    catch (const NotFoundError& e) {
        Logger::write(std::string("Не найдено: ") + e.what());
        QMessageBox::warning(this, "Не найдено", q(e.what()));
    }
    catch (const DuplicateError& e) {
        Logger::write(std::string("Дубликат: ") + e.what());
        QMessageBox::warning(this, "Уже существует", q(e.what()));
    }
    catch (const ValidationError& e) {
        Logger::write(std::string("Некорректные данные: ") + e.what());
        QMessageBox::warning(this, "Некорректные данные", q(e.what()));
    }
    catch (const FileError& e) {
        Logger::write(std::string("Ошибка файла: ") + e.what());
        QMessageBox::critical(this, "Ошибка работы с файлом", q(e.what()));
    }
    catch (const CafeError& e) {
        Logger::write(std::string("Ошибка: ") + e.what());
        QMessageBox::critical(this, "Ошибка", q(e.what()));
    }
    catch (const std::exception& e) {
        Logger::write(std::string("Непредвиденная ошибка: ") + e.what());
        QMessageBox::critical(this, "Непредвиденная ошибка", q(e.what()));
    }
    refreshAll();
    return ok;
}

void MainWindow::later(std::function<void()> action) {
    QTimer::singleShot(0, this, std::move(action));
}

void MainWindow::act(std::function<void()> action) {
    later([this, action]() { run(action); });
}

QWidget* MainWindow::rowButtons(const std::vector<RowButton>& buttons) {
    auto* box = new RowBox;
    auto* layout = new QHBoxLayout(box);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(6);

    int totalWidth = 12;
    for (std::size_t i = 0; i < buttons.size(); ++i) {
        const auto& item = buttons[i];
        auto* button = new QPushButton(item.text, box);
        button->setEnabled(item.enabled);
        button->setProperty("inTable", true);
        if (item.primary) button->setProperty("primary", true);
        if (item.danger) button->setProperty("danger", true);
        button->ensurePolished();

        QFont font = button->font();
        if (item.primary) font.setBold(true);
        QFontMetrics fm(font);
        int width = std::max(fm.horizontalAdvance(item.text) + 28, button->sizeHint().width() + 6);
        button->setFixedSize(width, 30);

        totalWidth += width + (i > 0 ? 6 : 0);
        std::function<void()> action = item.action;
        connect(button, &QPushButton::clicked, this, [this, action]() { act(action); });
        layout->addWidget(button);
    }
    layout->addStretch(1);
    box->setMinimumSize(totalWidth, 38);
    return box;
}

QWidget* MainWindow::stepper(int value, const std::function<void()>& onMinus,
    const std::function<void()>& onPlus) {
    auto* box = new RowBox;
    auto* layout = new QHBoxLayout(box);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(6);
    auto* minus = new QPushButton("-", box);
    auto* label = new QLabel(QString::number(value), box);
    auto* plus = new QPushButton("+", box);
    minus->setProperty("compact", true);
    plus->setProperty("compact", true);
    minus->setFixedSize(30, 30);
    plus->setFixedSize(30, 30);
    label->setAlignment(Qt::AlignCenter);
    int labelWidth = std::max(30, label->fontMetrics().horizontalAdvance(label->text()) + 8);
    label->setMinimumWidth(labelWidth);
    layout->addStretch(1);
    layout->addWidget(minus);
    layout->addWidget(label);
    layout->addWidget(plus);
    layout->addStretch(1);
    connect(minus, &QPushButton::clicked, this, [this, onMinus]() { act(onMinus); });
    connect(plus, &QPushButton::clicked, this, [this, onPlus]() { act(onPlus); });
    box->setMinimumSize(12 + 30 + 6 + labelWidth + 6 + 30, 38);
    return box;
}

bool MainWindow::askPerson(const QString& title, QString& surname, QString& name,
    QString& phone, bool phoneEditable) {
    QDialog dialog(this);
    dialog.setWindowTitle(title);
    auto* form = new QFormLayout(&dialog);
    prepareForm(dialog, form, 440);
    auto* surnameEdit = new QLineEdit(surname, &dialog);
    auto* nameEdit = new QLineEdit(name, &dialog);
    auto* phoneEdit = new QLineEdit(phone, &dialog);
    phoneEdit->setReadOnly(!phoneEditable);
    phoneEdit->setPlaceholderText("+375291234567");
    form->addRow("Фамилия:", surnameEdit);
    form->addRow("Имя:", nameEdit);
    form->addRow("Телефон:", phoneEdit);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText("Сохранить");
    buttons->button(QDialogButtonBox::Ok)->setProperty("primary", true);
    buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) return false;
    surname = surnameEdit->text();
    name = nameEdit->text();
    phone = phoneEdit->text();
    return true;
}

void MainWindow::refreshAll() {
    refreshTables();
    refreshOrderPage();
    refreshSettingsAccess();
    refreshMenu();
    refreshCustomers();
    refreshStaff();
    refreshTablesTab();
    refreshOrders();
    refreshComboTab();
}

QWidget* MainWindow::buildTablesPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);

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
        act([this]() { screens_->setCurrentIndex(kSettingsScreen); });
        });
    connect(tableOrderButton, &QPushButton::clicked, this, [this]() { act([this]() { chooseTableForOrder(); }); });
    connect(quickButton, &QPushButton::clicked, this, [this]() { act([this]() { openOrderFor(""); }); });
    connect(employeeBox_, &QComboBox::activated, this, [this](int index) {
        std::string phone = employeeBox_->itemData(index).toString().toStdString();
        act([this, phone]() { chooseEmployee(phone); });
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
    setupTable(currentOrdersTable_, { "Стол", "Статус", "Сумма" });
    ordersLayout->addWidget(currentOrdersTable_, 1);
    ordersLayout->addWidget(new QLabel("Неоплаченный заказ можно открыть для правки: клик по столу или двойной клик по строке."));
    connect(currentOrdersTable_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        QTableWidgetItem* item = currentOrdersTable_->item(row, 0);
        if (item == nullptr) return;
        std::string name = item->text().toStdString();
        act([this, name]() { tableClicked(name); });
        });

    body->addWidget(tablesBox, 1);
    body->addWidget(ordersBox, 1);
    layout->addLayout(body, 1);
    return page;
}

const Order* MainWindow::orderOfTable(const Table& table) const {
    auto sameNumber = [&table](const Order& o) { return o.number() == table.orderNumber(); };
    if (table.status() == TableStatus::Unpaid) return cafe_.openOrders().findIf(sameNumber);
    if (table.status() == TableStatus::Occupied) return cafe_.history().findIf(sameNumber);
    return nullptr;
}

void MainWindow::refreshTables() {
    employeeBox_->blockSignals(true);
    employeeBox_->clear();
    int currentIndex = -1;
    for (const auto& employee : cafe_.staff().all()) {
        QString title = q(employee->fullName());
        if (employee->isAdmin()) title += " (администратор)";
        employeeBox_->addItem(title, q(employee->phone()));
        if (employee->phone() == cafe_.activePhone()) currentIndex = employeeBox_->count() - 1;
    }
    employeeBox_->setCurrentIndex(currentIndex);
    employeeBox_->blockSignals(false);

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

        auto* big = new QPushButton(q(name) + "\n" + q(table.statusText()));
        big->setProperty("tableStatus", status);
        big->setMinimumHeight(96);
        big->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        connect(big, &QPushButton::clicked, this, [this, name]() { act([this, name]() { tableClicked(name); }); });
        cellLayout->addWidget(big, 0, 0);

        if (!table.isFree()) {
            auto* dots = new QPushButton("⋮");
            dots->setProperty("dots", true);
            dots->setProperty("dotsStatus", status);
            dots->setCursor(Qt::PointingHandCursor);
            dots->setFixedSize(32, 30);
            connect(dots, &QPushButton::clicked, this, [this, name, dots]() {
                later([this, name, dots]() { showTableMenu(name, dots); });
                });
            cellLayout->addWidget(dots, 0, 0, Qt::AlignTop | Qt::AlignRight);
        }
        tablesGrid_->addWidget(cellBox, index / columns, index % columns);
        ++index;
    }
    tablesGrid_->setRowStretch(index / columns + 1, 1);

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
        auto* statusItem = cell(q(table.statusText()));
        statusItem->setBackground(QBrush(color));
        statusItem->setForeground(QBrush(Theme::textOn(color)));
        currentOrdersTable_->setItem(row, 0, cell(q(table.name())));
        currentOrdersTable_->setItem(row, 1, statusItem);
        currentOrdersTable_->setItem(row, 2, cell(order ? q(formatMoney(order->total())) : QString("-"), true));
        ++row;
    }
}

void MainWindow::tableClicked(const std::string& tableName) {
    const Table* table = cafe_.tables().findIf([&tableName](const Table& t) { return t.name() == tableName; });
    if (table == nullptr) throw NotFoundError("Стол «" + tableName + "» не найден");
    if (table->isFree()) {
        openOrderFor(tableName);
        return;
    }
    if (table->status() == TableStatus::Unpaid) {
        editOrderFor(tableName);
        return;
    }
    const Order* order = orderOfTable(*table);
    if (order != nullptr)
        QMessageBox::information(this, q(tableName + " (" + table->statusText() + ")"), q(toText(*order)));
}

void MainWindow::showTableMenu(const std::string& tableName, QWidget* anchor) {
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
        act([this, tableName]() { cafe_.payTable(tableName); });
    }
    else if (chosen == releaseAction) {
        act([this, tableName]() { cafe_.releaseTable(tableName); });
    }
    else if (chosen == moveAction) {
        act([this, tableName]() { moveTableDialog(tableName); });
    }
}

QStringList MainWindow::freeTableNames() const {
    QStringList names;
    for (const Table& table : cafe_.tables().all())
        if (table.isFree()) names << q(table.name());
    return names;
}

void MainWindow::chooseTableForOrder() {
    QStringList names = freeTableNames();
    if (names.isEmpty()) throw RuleViolationError("Свободных столов нет");
    bool ok = false;
    QString chosen = QInputDialog::getItem(this, "Заказ на стол", "Выберите свободный стол:",
        names, 0, false, &ok);
    if (!ok) return;
    openOrderFor(chosen.toStdString());
}

void MainWindow::moveTableDialog(const std::string& from) {
    QStringList names = freeTableNames();
    if (names.isEmpty()) throw RuleViolationError("Нет свободных столов для переноса");
    bool ok = false;
    QString chosen = QInputDialog::getItem(this, "Перенос заказа",
        q("Куда перенести заказ стола «" + from + "»?"),
        names, 0, false, &ok);
    if (!ok) return;
    cafe_.moveTable(from, chosen.toStdString());
}

QWidget* MainWindow::buildOrderPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);

    QPushButton* backButton = nullptr;
    layout->addWidget(makeTopBar(backButton, orderTitle_, "Заказ"));
    connect(backButton, &QPushButton::clicked, this, [this]() { act([this]() { leaveOrder(); }); });

    auto* body = new QHBoxLayout;

    auto* left = new QGroupBox("Меню");
    auto* leftLayout = new QVBoxLayout(left);

    orderDishSearch_ = new QLineEdit;
    orderDishSearch_->setPlaceholderText("Поиск блюда или комбо по названию (по всему меню)");
    orderDishSearch_->setClearButtonEnabled(true);
    leftLayout->addWidget(orderDishSearch_);
    connect(orderDishSearch_, &QLineEdit::textChanged, this, [this](const QString&) {
        refreshOrderPage();
        });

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
            openCategory_.clear();
            orderDishSearch_->blockSignals(true);
            orderDishSearch_->clear();
            orderDishSearch_->blockSignals(false);
            refreshOrderPage();
        }
        cashStack_->setCurrentIndex(0);
        });
    connect(dishList_, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        infoDish_ = item->data(Qt::UserRole).toString().toStdString();
        infoIsCombo_ = item->data(Qt::UserRole + 1).toBool();
        showDishInfo(infoDish_, infoIsCombo_);
        });
    connect(dishList_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        std::string name = item->data(Qt::UserRole).toString().toStdString();
        bool isCombo = item->data(Qt::UserRole + 1).toBool();
        act([this, name, isCombo]() {
            if (isCombo) cafe_.addComboToOrder(name, 1);
            else cafe_.addToOrder(name, 1);
            });
        });
    leftLayout->addWidget(cashStack_, 1);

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
    connect(findButton, &QPushButton::clicked, this, [this]() { act([this]() { useCustomerFromEdit(); }); });
    connect(customerPhoneEdit_, &QLineEdit::returnPressed, this, [this]() { act([this]() { useCustomerFromEdit(); }); });
    connect(newCustomerButton, &QPushButton::clicked, this, [this]() { act([this]() { addCustomerToOrder(); }); });
    connect(resetButton, &QPushButton::clicked, this, [this]() { act([this]() { cafe_.clearOrderCustomer(); }); });

    rightLayout->addWidget(new QLabel("Заказ (перетащите сюда блюдо или комбо):"));
    orderTable_ = new OrderTable;
    setupTable(orderTable_, { "Блюдо", "Цена", "Количество", "Сумма", "" });
    orderTable_->setWordWrap(true);
    orderTable_->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    orderTable_->verticalHeader()->setMinimumSectionSize(48);
    orderTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    orderTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    setupActionColumn(orderTable_, 2);
    orderTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    setupActionColumn(orderTable_, 4);
    orderTable_->onItemDropped = [this](const QString& name, bool isCombo) {
        std::string itemName = name.toStdString();
        act([this, itemName, isCombo]() {
            if (isCombo) cafe_.addComboToOrder(itemName, 1);
            else cafe_.addToOrder(itemName, 1);
            });
        };
    rightLayout->addWidget(orderTable_, 1);

    auto* commentRow = new QHBoxLayout;
    commentRow->addWidget(new QLabel("Комментарий:"));
    commentEdit_ = new QLineEdit;
    commentRow->addWidget(commentEdit_, 1);
    rightLayout->addLayout(commentRow);
    connect(commentEdit_, &QLineEdit::textEdited, this, [this](const QString& text) {
        if (cafe_.hasDraft()) cafe_.setOrderComment(text.toStdString());
        });
    connect(commentEdit_, &QLineEdit::editingFinished, this, [this]() {
        if (!cafe_.hasDraft()) return;
        cafe_.setOrderComment(commentEdit_->text().toStdString());
        commentEdit_->setText(q(cafe_.currentOrder().comment()));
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
        act([this]() { cafe_.clearCurrentOrder(); commentEdit_->clear(); });
        });
    connect(precheckButton_, &QPushButton::clicked, this, [this]() { act([this]() { sendPrecheck(); }); });
    connect(payButton, &QPushButton::clicked, this, [this]() { act([this]() { payOrder(); }); });

    body->addWidget(left, 1);
    body->addWidget(right, 1);
    layout->addLayout(body, 1);
    return page;
}

void MainWindow::openOrderFor(const std::string& tableName) {
    cafe_.startOrder(tableName);
    openCategory_.clear();
    infoDish_.clear();
    infoIsCombo_ = false;
    orderDishSearch_->blockSignals(true);
    orderDishSearch_->clear();
    orderDishSearch_->blockSignals(false);
    commentEdit_->clear();
    cashStack_->setCurrentIndex(0);
    screens_->setCurrentIndex(kOrderScreen);
}

void MainWindow::editOrderFor(const std::string& tableName) {
    cafe_.editOrder(tableName);
    openCategory_.clear();
    infoDish_.clear();
    infoIsCombo_ = false;
    orderDishSearch_->blockSignals(true);
    orderDishSearch_->clear();
    orderDishSearch_->blockSignals(false);
    commentEdit_->clear();
    cashStack_->setCurrentIndex(0);
    screens_->setCurrentIndex(kOrderScreen);
}

void MainWindow::leaveOrder() {
    if (cafe_.hasDraft()) {
        if (cafe_.draftChanged() &&
            !confirm(this, cafe_.isEditingOrder() ? "Выйти без сохранения? Изменения заказа будут отменены."
                : "Выйти без сохранения? Блюда из заказа будут убраны."))
            return;
        cafe_.cancelOrder();
    }
    screens_->setCurrentIndex(kTablesScreen);
}

void MainWindow::sendPrecheck() {
    cafe_.setOrderComment(commentEdit_->text().toStdString());
    std::string table = cafe_.currentOrder().tableName();
    int number = cafe_.currentOrder().number();
    bool editing = cafe_.isEditingOrder();
    cafe_.sendPrecheck();
    commentEdit_->clear();
    screens_->setCurrentIndex(kTablesScreen);
    if (editing) {
        QMessageBox::information(this, "Изменения сохранены",
            q("Заказ №" + std::to_string(number) + " обновлён.\n" + table + " ожидает оплаты."));
    }
    else {
        QMessageBox::information(this, "Пречек оформлен",
            q("Заказ №" + std::to_string(number) + " отправлен на кухню.\n" + table +
                " ожидает оплаты."));
    }
}

void MainWindow::payOrder() {
    cafe_.setOrderComment(commentEdit_->text().toStdString());
    double total = cafe_.currentOrder().total();
    int number = cafe_.payCurrentOrder();
    commentEdit_->clear();
    screens_->setCurrentIndex(kTablesScreen);
    QMessageBox::information(this, "Заказ оплачен",
        q("Заказ №" + std::to_string(number) + " оплачен.\nИтого: " + formatMoney(total)));
}

void MainWindow::chooseEmployee(const std::string& phone) {
    const EmployeePtr* found = cafe_.staff().findIf(
        [&phone](const EmployeePtr& e) { return e->phone() == phone; });
    std::string password;
    if (found != nullptr && (*found)->isAdmin()) {
        bool ok = false;
        QString text = QInputDialog::getText(this, "Вход администратора",
            "Введите пароль администратора:",
            QLineEdit::Password, "", &ok);
        if (!ok) return;
        password = text.toStdString();
    }
    cafe_.selectEmployee(phone, password);
}

void MainWindow::useCustomerFromEdit() {
    const Customer& found = cafe_.findCustomerByPhonePart(customerPhoneEdit_->text().toStdString());
    cafe_.setOrderCustomer(found.phone());
    customerPhoneEdit_->clear();
}

void MainWindow::addCustomerToOrder() {
    QString surname, name, phone;
    if (!askPerson("Новый клиент", surname, name, phone, true)) return;
    cafe_.addCustomer(surname.toStdString(), name.toStdString(), phone.toStdString());
    cafe_.setOrderCustomer(trim(phone.toStdString()));
}

void MainWindow::showDishInfo(const std::string& name, bool isCombo) {
    if (isCombo) {
        const Combo* combo = cafe_.findCombo(name);
        if (combo == nullptr) {
            dishInfo_->setText("Нажмите на блюдо или комбо, чтобы увидеть состав.");
            return;
        }
        QStringList parts;
        for (const std::string& dishName : combo->dishNames()) {
            const Dish* dish = cafe_.findDish(dishName);
            QString item = q(dishName).toHtmlEscaped();
            if (dish != nullptr) item += " (" + q(formatMoney(dish->price())) + ")";
            parts << item;
        }
        QString text = "<b>" + q(combo->name()).toHtmlEscaped() + "</b> · Комбо (скидка " +
            QString::number(combo->discountPercent()) + "%)";
        text += "<br>Состав: " + parts.join(", ");
        text += "<br>Без скидки: " + q(formatMoney(cafe_.comboOriginalPrice(*combo))) +
            " · Со скидкой: <b>" + q(formatMoney(cafe_.comboFinalPrice(*combo))) + "</b>";
        text += "<br>Статус: " + q(cafe_.comboStatusText(*combo)).toHtmlEscaped();
        dishInfo_->setText(text);
        return;
    }

    const Dish* dish = cafe_.findDish(name);
    if (dish == nullptr) {
        dishInfo_->setText("Нажмите на блюдо или комбо, чтобы увидеть состав.");
        return;
    }
    QString text = "<b>" + q(dish->name()).toHtmlEscaped() + "</b>";
    if (dish->amount() > 0) text += " · " + q(dish->amountText()).toHtmlEscaped();
    text += "<br>Состав: " + q(dish->ingredientsText()).toHtmlEscaped();
    text += dish->isMadeToOrder() ? QString("<br>Готовится под заказ")
        : "<br>Остаток порций: " + QString::number(dish->portions());
    if (dish->isStopped()) text += " (блюдо в стоп-листе)";
    dishInfo_->setText(text);
}

void MainWindow::populateOrderCategories() {
    while (std::unique_ptr<QLayoutItem> item{ categoryGrid_->takeAt(0) }) {
        std::unique_ptr<QWidget> widget{ item->widget() };
    }
    int index = 0;
    for (const auto& category : cafe_.categories().all()) {
        std::string name = category.name();
        auto* button = new QPushButton(q(name));
        button->setStyleSheet(Theme::categoryButtonStyle(categoryColor(name), name == openCategory_));
        button->setMinimumHeight(84);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        connect(button, &QPushButton::clicked, this, [this, name]() {
            later([this, name]() {
                openCategory_ = name;
                infoDish_.clear();
                infoIsCombo_ = false;
                refreshOrderPage();
                cashStack_->setCurrentIndex(1);
                });
            });
        categoryGrid_->addWidget(button, index / 2, index % 2);
        ++index;
    }
    categoryGrid_->setRowStretch(index / 2 + 1, 1);
}

void MainWindow::addOrderDishItem(const Dish& dish, const QString& categoryTitle) {
    QString text = q(dish.name());
    if (dish.amount() > 0) text += "  ·  " + q(dish.amountText());
    if (!categoryTitle.isEmpty()) text += "  ·  " + categoryTitle;
    text += "\n" + q(formatMoney(dish.price()));
    text += dish.isMadeToOrder() ? QString("   ·   готовится под заказ")
        : "   ·   осталось " + QString::number(dish.portions());
    if (dish.isStopped()) text += "   ·   СТОП-ЛИСТ";
    auto* item = new QListWidgetItem(text, dishList_);
    item->setData(Qt::UserRole, q(dish.name()));
    item->setData(Qt::UserRole + 1, false);
    bool unavailable = dish.isStopped() || (!dish.isMadeToOrder() && dish.portions() == 0);
    if (unavailable) item->setForeground(QBrush(QColor(Theme::textMuted)));
}

void MainWindow::addOrderComboItem(const Combo& combo, bool showTag) {
    double orig = cafe_.comboOriginalPrice(combo);
    double finalPrice = cafe_.comboFinalPrice(combo);
    QString text = q(combo.name());
    if (showTag) text += "  ·  Комбо";
    text += "\n" + q(formatMoney(finalPrice)) + " (вместо " + q(formatMoney(orig)) +
        ", -" + QString::number(combo.discountPercent()) + "%)   ·   " + q(combo.dishesText());
    bool available = cafe_.isComboAvailable(combo);
    if (!available) text += "   ·   НЕДОСТУПНО";
    auto* item = new QListWidgetItem(text, dishList_);
    item->setData(Qt::UserRole, q(combo.name()));
    item->setData(Qt::UserRole + 1, true);
    if (!available) item->setForeground(QBrush(QColor(Theme::textMuted)));
}

void MainWindow::populateOrderSearchResults(const QString& query) {
    int foundCount = 0;
    for (const auto& category : cafe_.categories().all()) {
        for (const auto& dish : category.dishes()) {
            if (!q(dish.name()).contains(query, Qt::CaseInsensitive)) continue;
            addOrderDishItem(dish, q(category.name()));
            ++foundCount;
        }
    }
    for (const auto& combo : cafe_.combos().all()) {
        if (!q(combo.name()).contains(query, Qt::CaseInsensitive)) continue;
        addOrderComboItem(combo, true);
        ++foundCount;
    }
    openCategoryLabel_->setText("Поиск «" + query + "»: найдено " + QString::number(foundCount));
    openCategoryLabel_->setStyleSheet(Theme::categoryLabelStyle(QColor(Theme::headerBg)));
    cashStack_->setCurrentIndex(1);
}

void MainWindow::populateOrderComboList() {
    QColor color = categoryColor(Cafe::COMBO_CATEGORY);
    openCategoryLabel_->setText(q(Cafe::COMBO_CATEGORY));
    openCategoryLabel_->setStyleSheet(Theme::categoryLabelStyle(color));
    for (const auto& combo : cafe_.combos().all()) {
        addOrderComboItem(combo, false);
    }
}

void MainWindow::populateOrderCategoryDishes() {
    const Category* open = cafe_.categories().findIf(
        [this](const Category& c) { return c.name() == openCategory_; });
    if (open == nullptr) {
        openCategory_.clear();
        cashStack_->setCurrentIndex(0);
        return;
    }
    QColor color = categoryColor(open->name());
    openCategoryLabel_->setText(q(open->name()));
    openCategoryLabel_->setStyleSheet(Theme::categoryLabelStyle(color));
    for (const auto& dish : open->dishes()) {
        addOrderDishItem(dish, QString());
    }
}

void MainWindow::populateOrderMenuItems() {
    dishList_->clear();
    QString query = orderDishSearch_->text().trimmed();
    if (!query.isEmpty()) {
        populateOrderSearchResults(query);
    }
    else if (openCategory_ == Cafe::COMBO_CATEGORY &&
        cafe_.categories().findIf([](const Category& c) { return c.name() == Cafe::COMBO_CATEGORY; }) != nullptr) {
        populateOrderComboList();
    }
    else {
        populateOrderCategoryDishes();
    }
    showDishInfo(infoDish_, infoIsCombo_);
}

void MainWindow::populateOrderCart() {
    const Order& order = cafe_.currentOrder();
    if (order.customerPhone().empty()) {
        customerLabel_->setText("Клиент не выбран, скидки нет");
    }
    else {
        customerLabel_->setText(q("Клиент: " + order.customerName() + " (" + order.customerPhone() +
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
        orderTable_->setItem(row, 0, cell(item.title));
        orderTable_->setItem(row, 1, cell(q(formatMoney(item.unitPrice)), true));
        std::string key = item.key;
        int qty = item.quantity;
        if (item.isCombo) {
            orderTable_->setCellWidget(row, 2, stepper(qty,
                [this, key]() { cafe_.removeComboFromOrder(key, 1); },
                [this, key]() { cafe_.addComboToOrder(key, 1); }));
            orderTable_->setCellWidget(row, 4, rowButtons({
                { "Убрать", [this, key, qty]() { cafe_.removeComboFromOrder(key, qty); }, true, true }
                }));
        }
        else {
            orderTable_->setCellWidget(row, 2, stepper(qty,
                [this, key]() { cafe_.removeFromOrder(key, 1); },
                [this, key]() { cafe_.addToOrder(key, 1); }));
            orderTable_->setCellWidget(row, 4, rowButtons({
                { "Убрать", [this, key, qty]() { cafe_.removeFromOrder(key, qty); }, true, true }
                }));
        }
        orderTable_->setItem(row, 3, cell(q(formatMoney(item.sum)), true));
        ++row;
    }
    fitActionColumn(orderTable_, 2);
    fitActionColumn(orderTable_, 4);

    if (!commentEdit_->hasFocus()) commentEdit_->setText(q(order.comment()));
    totalLabel_->setText(
        "<span style='font-size:10pt'>Сумма: " + q(formatMoney(order.subtotal())) +
        "&nbsp;&nbsp;&nbsp;&nbsp;Скидка (" + QString::number(order.discountPercent()) + "%): -" +
        q(formatMoney(order.discountAmount())) + "</span><br>" +
        "<span style='font-size:17pt; font-weight:bold; color:" + QString(Theme::accent) + "'>ИТОГО: " +
        q(formatMoney(order.total())) + "</span>");
}

void MainWindow::refreshOrderPage() {
    const Order& order = cafe_.currentOrder();
    bool editing = cafe_.isEditingOrder();
    QString title = order.tableName().empty() ? QString("Быстрый заказ") : q(order.tableName());
    if (editing) title += "  ·  заказ №" + QString::number(order.number()) + " (редактирование)";
    orderTitle_->setText(title);
    precheckButton_->setVisible(!order.tableName().empty());
    precheckButton_->setText(editing ? "Сохранить изменения" : "Пречек");

    populateOrderCategories();
    populateOrderMenuItems();
    populateOrderCart();
}

QWidget* MainWindow::buildSettingsPage() {
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);

    QPushButton* backButton = nullptr;
    QLabel* title = nullptr;
    layout->addWidget(makeTopBar(backButton, title, "Настройки"));
    connect(backButton, &QPushButton::clicked, this, [this]() {
        act([this]() { screens_->setCurrentIndex(kTablesScreen); });
        });

    settingsTabs_ = new QTabWidget;
    settingsTabs_->addTab(buildMenuTab(), "Меню");
    settingsTabs_->addTab(buildStaffTab(), "Сотрудники");
    settingsTabs_->addTab(buildCustomersTab(), "Клиенты");
    settingsTabs_->addTab(buildTablesTab(), "Столы");
    settingsTabs_->addTab(buildOrdersTab(), "Заказы");
    settingsTabs_->addTab(buildComboTab(), "Комбо и аналитика");
    layout->addWidget(settingsTabs_, 1);
    return page;
}

void MainWindow::refreshSettingsAccess() {
    bool admin = cafe_.isAdmin();
    settingsTabs_->setTabVisible(kStaffTab, admin);
    settingsTabs_->setTabVisible(kTablesTab, admin);
    int current = settingsTabs_->currentIndex();
    if (!admin && (current == kStaffTab || current == kTablesTab))
        settingsTabs_->setCurrentIndex(kMenuTab);
}

QWidget* MainWindow::buildMenuTab() {
    auto* tab = new QWidget;
    auto* layout = new QVBoxLayout(tab);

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
    setupTable(menuCategories_, { "Категория", "Блюд", "Действия" });
    menuCategories_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    setupActionColumn(menuCategories_, 2);
    leftLayout->addWidget(menuCategories_, 1);

    connect(addCategoryButton_, &QPushButton::clicked, this, [this]() {
        std::string name = menuCategoryEdit_->text().toStdString();
        act([this, name]() {
            cafe_.addCategory(name);
            menuCategory_ = trim(name);
            menuCategoryEdit_->clear();
            });
        });
    connect(menuCategories_, &QTableWidget::cellClicked, this, [this](int row, int) {
        QTableWidgetItem* item = menuCategories_->item(row, 0);
        if (item == nullptr) return;
        std::string name = item->text().toStdString();
        later([this, name]() {
            menuCategory_ = name;
            refreshMenu();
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
    connect(menuSearch_, &QLineEdit::textChanged, this, [this](const QString&) { refreshMenu(); });
    menuDishes_ = new QTableWidget;
    setupTable(menuDishes_, { "Название", "Категория", "Вес / объём", "Цена", "Остаток", "Стоп-лист", "Состав", "Действия" });
    menuDishes_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    menuDishes_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    setupActionColumn(menuDishes_, 4);
    menuDishes_->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Stretch);
    setupActionColumn(menuDishes_, 7);
    rightLayout->addWidget(menuDishes_, 1);
    connect(addDishButton_, &QPushButton::clicked, this, [this]() { act([this]() { addDishDialog(); }); });

    body->addWidget(leftBox, 2);
    body->addWidget(rightBox, 5);
    layout->addLayout(body, 1);
    return tab;
}

void MainWindow::addDishDialog() {
    if (menuCategory_.empty()) throw ValidationError("Сначала выберите категорию слева");
    if (menuCategory_ == Cafe::COMBO_CATEGORY)
        throw RuleViolationError("Комбо создаются на вкладке «Комбо и аналитика»");
    QString name, unit = "г", ingredients;
    double price = 0.0;
    int portions = 10;
    int amount = 0;
    bool madeToOrder = false;
    if (!askDish(this, "Новое блюдо в категории «" + q(menuCategory_) + "»", true,
        name, price, portions, amount, unit, madeToOrder, ingredients))
        return;
    cafe_.addDish(menuCategory_, Dish(name.toStdString(), price, split(ingredients.toStdString(), ','),
        portions, amount, unit.toStdString(), madeToOrder));
}

void MainWindow::editDishDialog(const std::string& dishName) {
    const Dish* dish = cafe_.findDish(dishName);
    if (dish == nullptr) throw NotFoundError("Блюдо «" + dishName + "» не найдено");
    QString name = q(dish->name());
    QString unit = q(dish->unit());
    QString ingredients = q(dish->ingredientsText());
    double price = dish->price();
    int portions = dish->portions();
    int amount = dish->amount();
    bool madeToOrder = dish->isMadeToOrder();
    if (!askDish(this, "Изменить блюдо", false, name, price, portions, amount, unit, madeToOrder, ingredients))
        return;
    cafe_.editDish(dishName, name.toStdString(), price, split(ingredients.toStdString(), ','),
        amount, unit.toStdString(), madeToOrder);
}

void MainWindow::populateMenuCategories(bool admin) {
    menuCategories_->setRowCount(0);
    menuCategories_->setRowCount(static_cast<int>(cafe_.categories().size()));
    int row = 0;
    for (const auto& category : cafe_.categories().all()) {
        std::string name = category.name();
        auto* nameItem = cell(q(name));
        QColor color = categoryColor(name);
        nameItem->setBackground(QBrush(color));
        nameItem->setForeground(QBrush(Theme::textOn(color)));
        menuCategories_->setItem(row, 0, nameItem);
        int count = (name == Cafe::COMBO_CATEGORY)
            ? static_cast<int>(cafe_.combos().size())
            : static_cast<int>(category.dishes().size());
        menuCategories_->setItem(row, 1, cell(QString::number(count), true));
        bool canDelete = admin && !(name == Cafe::COMBO_CATEGORY && !cafe_.combos().empty());
        menuCategories_->setCellWidget(row, 2, rowButtons({
            { "Удалить", [this, name]() {
                if (!confirm(this, "Удалить категорию «" + q(name) + "» со всеми блюдами?")) return;
                cafe_.removeCategory(name);
            }, canDelete, true }
            }));
        if (name == menuCategory_) menuCategories_->selectRow(row);
        ++row;
    }
    fitActionColumn(menuCategories_, 2);
}

void MainWindow::collectMenuDishes(const QString& query, const Category* selected,
    std::vector<std::pair<const Category*, const Dish*>>& out) const {
    if (query.isEmpty()) {
        if (selected == nullptr) return;
        for (const auto& dish : selected->dishes()) {
            out.emplace_back(selected, &dish);
        }
        return;
    }
    for (const auto& category : cafe_.categories().all()) {
        for (const auto& dish : category.dishes()) {
            if (q(dish.name()).contains(query, Qt::CaseInsensitive)) {
                out.emplace_back(&category, &dish);
            }
        }
    }
}

void MainWindow::addMenuDishRow(int row, const Category& category, const Dish& dish, bool admin) {
    std::string name = dish.name();
    menuDishes_->setItem(row, 0, cell(q(name)));
    auto* categoryItem = cell(q(category.name()));
    QColor categoryTone = categoryColor(category.name());
    categoryItem->setBackground(QBrush(categoryTone));
    categoryItem->setForeground(QBrush(Theme::textOn(categoryTone)));
    menuDishes_->setItem(row, 1, categoryItem);
    menuDishes_->setItem(row, 2, cell(q(dish.amountText()), true));
    menuDishes_->setItem(row, 3, cell(q(formatMoney(dish.price())), true));

    if (dish.isMadeToOrder()) {
        auto* note = cell("под заказ");
        note->setTextAlignment(Qt::AlignCenter);
        note->setForeground(QBrush(QColor(Theme::textMuted)));
        menuDishes_->setItem(row, 4, note);
    }
    else {
        menuDishes_->setCellWidget(row, 4, stepper(dish.portions(),
            [this, name]() { cafe_.changeDishPortions(name, -1); },
            [this, name]() { cafe_.changeDishPortions(name, +1); }));
    }

    auto* stopBox = new QWidget;
    auto* stopLayout = new QHBoxLayout(stopBox);
    stopLayout->setContentsMargins(0, 0, 0, 0);
    stopLayout->setAlignment(Qt::AlignCenter);
    auto* stopCheck = new QCheckBox;
    stopCheck->setChecked(dish.isStopped());
    stopLayout->addWidget(stopCheck);
    connect(stopCheck, &QCheckBox::clicked, this, [this, name](bool checked) {
        act([this, name, checked]() { cafe_.setDishStopped(name, checked); });
        });
    menuDishes_->setCellWidget(row, 5, stopBox);

    menuDishes_->setItem(row, 6, cell(q(dish.ingredientsText())));
    menuDishes_->setCellWidget(row, 7, rowButtons({
        { "Изменить", [this, name]() { editDishDialog(name); }, admin },
        { "Удалить", [this, name]() {
            if (!confirm(this, "Удалить блюдо «" + q(name) + "»?")) return;
            cafe_.removeDish(name);
        }, admin, true }
        }));
}

void MainWindow::addMenuComboRow(int row, const Combo& combo, bool admin) {
    std::string name = combo.name();
    menuDishes_->setItem(row, 0, cell(q(name)));
    auto* categoryItem = cell(q(Cafe::COMBO_CATEGORY));
    QColor categoryTone = categoryColor(Cafe::COMBO_CATEGORY);
    categoryItem->setBackground(QBrush(categoryTone));
    categoryItem->setForeground(QBrush(Theme::textOn(categoryTone)));
    menuDishes_->setItem(row, 1, categoryItem);
    menuDishes_->setItem(row, 2, cell("набор"));
    menuDishes_->setItem(row, 3, cell(q(formatMoney(cafe_.comboFinalPrice(combo))), true));

    auto* availItem = cell(cafe_.isComboAvailable(combo) ? QString("доступно") : QString("нет в наличии"));
    availItem->setTextAlignment(Qt::AlignCenter);
    if (!cafe_.isComboAvailable(combo)) availItem->setForeground(QBrush(QColor(Theme::textMuted)));
    menuDishes_->setItem(row, 4, availItem);

    auto* dashItem = cell("-");
    dashItem->setTextAlignment(Qt::AlignCenter);
    menuDishes_->setItem(row, 5, dashItem);

    QString details = q(combo.dishesText() + " (без скидки " +
        formatMoney(cafe_.comboOriginalPrice(combo)) + ", скидка " +
        std::to_string(combo.discountPercent()) + "%)");
    menuDishes_->setItem(row, 6, cell(details));
    menuDishes_->setCellWidget(row, 7, rowButtons({
        { "Изменить", [this, name]() { editComboDialog(name); }, admin },
        { "Удалить", [this, name]() {
            if (!confirm(this, "Удалить комбо «" + q(name) + "»?")) return;
            cafe_.removeCombo(name);
        }, admin, true }
        }));
}

void MainWindow::populateMenuDishes(bool admin, const Category* selected) {
    QString query = menuSearch_->text().trimmed();
    menuDishes_->setRowCount(0);
    if (query.isEmpty() && selected == nullptr) {
        menuDishesTitle_->setText("Выберите категорию слева");
        fitActionColumn(menuDishes_, 4);
        fitActionColumn(menuDishes_, 7);
        return;
    }

    std::vector<std::pair<const Category*, const Dish*>> foundDishes;
    std::vector<const Combo*> foundCombos;

    if (query.isEmpty() && menuCategory_ == Cafe::COMBO_CATEGORY) {
        for (const auto& combo : cafe_.combos().all()) foundCombos.push_back(&combo);
        menuDishesTitle_->setText("Категория: Комбо (комбо-наборы)");
    }
    else {
        collectMenuDishes(query, selected, foundDishes);
        if (!query.isEmpty()) {
            for (const auto& combo : cafe_.combos().all()) {
                if (q(combo.name()).contains(query, Qt::CaseInsensitive)) foundCombos.push_back(&combo);
            }
            int totalFound = static_cast<int>(foundDishes.size() + foundCombos.size());
            menuDishesTitle_->setText("Поиск «" + query + "»: найдено " + QString::number(totalFound));
        }
        else {
            menuDishesTitle_->setText(q("Категория: " + selected->name()));
        }
    }

    menuDishes_->setRowCount(static_cast<int>(foundDishes.size() + foundCombos.size()));
    int row = 0;
    for (const auto& item : foundDishes) {
        addMenuDishRow(row++, *item.first, *item.second, admin);
    }
    for (const Combo* combo : foundCombos) {
        addMenuComboRow(row++, *combo, admin);
    }
    fitActionColumn(menuDishes_, 4);
    fitActionColumn(menuDishes_, 7);
}

void MainWindow::refreshMenu() {
    bool admin = cafe_.isAdmin();
    menuNotice_->setVisible(!admin);
    menuCategoryEdit_->setEnabled(admin);
    addCategoryButton_->setEnabled(admin);

    const Category* selected = cafe_.categories().findIf(
        [this](const Category& c) { return c.name() == menuCategory_; });
    if (selected == nullptr && !cafe_.categories().empty()) {
        selected = &cafe_.categories().all().front();
        menuCategory_ = selected->name();
    }
    if (selected == nullptr) menuCategory_.clear();
    addDishButton_->setEnabled(admin && menuCategory_ != Cafe::COMBO_CATEGORY);

    populateMenuCategories(admin);
    populateMenuDishes(admin, selected);
}

QWidget* MainWindow::buildCustomersTab() {
    auto* tab = new QWidget;
    auto* layout = new QVBoxLayout(tab);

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
    setupTable(customersTable_, { "Фамилия", "Имя", "Телефон", "Накоплено", "Скидка", "Действия" });
    setupActionColumn(customersTable_, 5);
    customersTable_->horizontalHeader()->setSortIndicatorShown(true);
    layout->addWidget(customersTable_, 1);
    layout->addWidget(new QLabel("Нажмите на заголовок столбца, чтобы отсортировать."));

    connect(customerSearch_, &QLineEdit::textChanged, this, [this](const QString&) { refreshCustomers(); });
    connect(addButton, &QPushButton::clicked, this, [this]() { act([this]() { addCustomerDialog(); }); });

    connect(customersTable_->horizontalHeader(), &QHeaderView::sectionClicked, this, [this](int column) {
        if (column > 4) return;
        if (customerSortColumn_ == column) customerSortAsc_ = !customerSortAsc_;
        else { customerSortColumn_ = column; customerSortAsc_ = true; }
        later([this]() { refreshCustomers(); });
        });

    return tab;
}

void MainWindow::addCustomerDialog() {
    QString surname, name, phone;
    if (!askPerson("Новый клиент", surname, name, phone, true)) return;
    cafe_.addCustomer(surname.toStdString(), name.toStdString(), phone.toStdString());
}

void MainWindow::editCustomerDialog(const std::string& phone) {
    const Customer* customer = cafe_.customers().findIf(
        [&phone](const Customer& c) { return c.phone() == phone; });
    if (customer == nullptr) throw NotFoundError("Клиент с телефоном " + phone + " не найден");
    QString surname = q(customer->surname());
    QString name = q(customer->name());
    QString newPhone = q(customer->phone());
    if (!askPerson("Изменить клиента", surname, name, newPhone, true)) return;
    cafe_.editCustomer(phone, surname.toStdString(), name.toStdString(), newPhone.toStdString());
}

void MainWindow::refreshCustomers() {
    std::string filter = trim(customerSearch_->text().toStdString());
    std::vector<const Customer*> rows;
    for (const auto& customer : cafe_.customers().all())
        if (filter.empty() || customer.phone().find(filter) != std::string::npos)
            rows.push_back(&customer);

    std::stable_sort(rows.begin(), rows.end(), [this](const Customer* a, const Customer* b) {
        bool less = false;
        bool greater = false;
        switch (customerSortColumn_) {
        case 0: less = a->surname() < b->surname(); greater = b->surname() < a->surname(); break;
        case 1: less = a->name() < b->name(); greater = b->name() < a->name(); break;
        case 2: less = a->phone() < b->phone(); greater = b->phone() < a->phone(); break;
        case 3: less = a->totalSpent() < b->totalSpent(); greater = b->totalSpent() < a->totalSpent(); break;
        default: less = a->discountPercent() < b->discountPercent();
            greater = b->discountPercent() < a->discountPercent(); break;
        }
        return customerSortAsc_ ? less : greater;
        });
    customersTable_->horizontalHeader()->setSortIndicator(
        customerSortColumn_, customerSortAsc_ ? Qt::AscendingOrder : Qt::DescendingOrder);

    customersTable_->setRowCount(0);
    customersTable_->setRowCount(static_cast<int>(rows.size()));
    int row = 0;
    for (const Customer* customer : rows) {
        std::string phone = customer->phone();
        customersTable_->setItem(row, 0, cell(q(customer->surname())));
        customersTable_->setItem(row, 1, cell(q(customer->name())));
        customersTable_->setItem(row, 2, cell(q(phone)));
        customersTable_->setItem(row, 3, cell(q(formatMoney(customer->totalSpent())), true));
        customersTable_->setItem(row, 4, cell(QString::number(customer->discountPercent()) + "%", true));
        customersTable_->setCellWidget(row, 5, rowButtons({
            { "Изменить", [this, phone]() { editCustomerDialog(phone); } },
            { "Удалить", [this, phone]() {
                if (!confirm(this, "Удалить клиента с телефоном " + q(phone) + "?")) return;
                cafe_.removeCustomer(phone);
            }, true, true }
            }));
        ++row;
    }
    fitActionColumn(customersTable_, 5);
}

QWidget* MainWindow::buildStaffTab() {
    auto* tab = new QWidget;
    auto* layout = new QVBoxLayout(tab);

    auto* top = new QHBoxLayout;
    staffInfo_ = new QLabel;
    addStaffButton_ = new QPushButton("+ Добавить сотрудника");
    addStaffButton_->setProperty("primary", true);
    top->addWidget(staffInfo_, 1);
    top->addWidget(addStaffButton_);
    layout->addLayout(top);

    staffTable_ = new QTableWidget;
    setupTable(staffTable_, { "Фамилия", "Имя", "Телефон", "Роль", "Заказов", "Выручка", "Действия" });
    setupActionColumn(staffTable_, 6);
    layout->addWidget(staffTable_, 1);
    layout->addWidget(new QLabel("«Выбрать» ставит сотрудника за кассу. Для администратора нужен пароль. "
        "Добавлять, изменять и удалять сотрудников может только администратор."));

    connect(addStaffButton_, &QPushButton::clicked, this, [this]() { act([this]() { addStaffDialog(); }); });
    return tab;
}

void MainWindow::addStaffDialog() {
    QString surname, name, phone;
    if (!askPerson("Новый сотрудник", surname, name, phone, true)) return;
    cafe_.addEmployee(surname.toStdString(), name.toStdString(), phone.toStdString());
}

void MainWindow::editStaffDialog(const std::string& phone) {
    const EmployeePtr* found = cafe_.staff().findIf(
        [&phone](const EmployeePtr& e) { return e->phone() == phone; });
    if (found == nullptr) throw NotFoundError("Сотрудник с телефоном " + phone + " не найден");
    QString surname = q((*found)->surname());
    QString name = q((*found)->name());
    QString shownPhone = q((*found)->phone());
    if (!askPerson("Изменить сотрудника", surname, name, shownPhone, false)) return;
    cafe_.editEmployee(phone, surname.toStdString(), name.toStdString());
}

void MainWindow::refreshStaff() {
    bool admin = cafe_.isAdmin();
    addStaffButton_->setEnabled(admin);

    const EmployeePtr* active = cafe_.staff().findIf(
        [this](const EmployeePtr& e) { return e->phone() == cafe_.activePhone(); });
    if (active == nullptr) {
        staffInfo_->setText("За кассой никто не выбран");
    }
    else {
        staffInfo_->setText(q("За кассой: " + (*active)->fullName() +
            (admin ? " (администратор: доступно редактирование)" : "")));
    }

    staffTable_->setRowCount(0);
    staffTable_->setRowCount(static_cast<int>(cafe_.staff().size()));
    int row = 0;
    for (const auto& employee : cafe_.staff().all()) {
        std::string phone = employee->phone();
        bool isActive = (phone == cafe_.activePhone());
        bool isAdminRow = employee->isAdmin();

        std::array<QTableWidgetItem*, 6> items = {
            cell(q(employee->surname())),
            cell(q(employee->name())),
            cell(q(phone)),
            cell(q(employee->type())),
            cell(QString::number(static_cast<int>(employee->receipts().size())), true),
            cell(q(formatMoney(employee->turnover())), true)
        };
        for (int col = 0; col < 6; ++col) {
            if (isActive) {
                QFont font = items[col]->font();
                font.setBold(true);
                items[col]->setFont(font);
            }
            staffTable_->setItem(row, col, items[col]);
        }
        staffTable_->setCellWidget(row, 6, rowButtons({
            { "Выбрать", [this, phone]() { chooseEmployee(phone); } },
            { "Изменить", [this, phone]() { editStaffDialog(phone); }, admin },
            { "Удалить", [this, phone]() {
                if (!confirm(this, "Удалить сотрудника с телефоном " + q(phone) + "?")) return;
                cafe_.removeEmployee(phone);
            }, admin && !isAdminRow, true }
            }));
        ++row;
    }
    fitActionColumn(staffTable_, 6);
}

QWidget* MainWindow::buildTablesTab() {
    auto* tab = new QWidget;
    auto* layout = new QVBoxLayout(tab);

    auto* top = new QHBoxLayout;
    top->addStretch(1);
    addTableButton_ = new QPushButton("+ Добавить стол");
    addTableButton_->setProperty("primary", true);
    top->addWidget(addTableButton_);
    layout->addLayout(top);

    tablesAdminTable_ = new QTableWidget;
    setupTable(tablesAdminTable_, { "Название", "Состояние", "Действия" });
    setupActionColumn(tablesAdminTable_, 2);
    layout->addWidget(tablesAdminTable_, 1);
    layout->addWidget(new QLabel("Переименовать можно любой стол, удалить - только свободный."));

    connect(addTableButton_, &QPushButton::clicked, this, [this]() {
        act([this]() {
            bool ok = false;
            QString name = QInputDialog::getText(this, "Новый стол", "Название стола:",
                QLineEdit::Normal, "", &ok);
            if (!ok) return;
            cafe_.addTable(name.toStdString());
            });
        });
    return tab;
}

void MainWindow::renameTableDialog(const std::string& tableName) {
    bool ok = false;
    QString name = QInputDialog::getText(this, "Переименовать стол", "Новое название:",
        QLineEdit::Normal, q(tableName), &ok);
    if (!ok) return;
    cafe_.renameTable(tableName, name.toStdString());
}

void MainWindow::refreshTablesTab() {
    bool admin = cafe_.isAdmin();
    addTableButton_->setEnabled(admin);
    tablesAdminTable_->setRowCount(0);
    tablesAdminTable_->setRowCount(static_cast<int>(cafe_.tables().size()));
    int row = 0;
    for (const Table& table : cafe_.tables().all()) {
        std::string name = table.name();
        tablesAdminTable_->setItem(row, 0, cell(q(name)));
        tablesAdminTable_->setItem(row, 1, cell(q(table.statusText())));
        tablesAdminTable_->setCellWidget(row, 2, rowButtons({
            { "Изменить название", [this, name]() { renameTableDialog(name); }, admin },
            { "Удалить", [this, name]() {
                if (!confirm(this, "Удалить стол «" + q(name) + "»?")) return;
                cafe_.removeTable(name);
            }, admin && table.isFree(), true }
            }));
        ++row;
    }
    fitActionColumn(tablesAdminTable_, 2);
}

QWidget* MainWindow::buildOrdersTab() {
    auto* tab = new QWidget;
    auto* layout = new QVBoxLayout(tab);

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

    connect(ordersSearchEdit_, &QLineEdit::textChanged, this, [this](const QString&) { refreshOrders(); });
    connect(ordersDateEdit_, &QLineEdit::textChanged, this, [this](const QString&) { refreshOrders(); });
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
    setupTable(openOrdersTable_, { "№", "Стол", "Сотрудник", "Клиент", "Итого", "Действия" });
    setupActionColumn(openOrdersTable_, 5);
    openLayout->addWidget(openOrdersTable_);

    closedOrdersBox_ = new QGroupBox("Закрытые заказы (оплачены)");
    auto* closedLayout = new QVBoxLayout(closedOrdersBox_);
    closedOrdersTable_ = new QTableWidget;
    setupTable(closedOrdersTable_, { "№", "Стол", "Дата", "Сотрудник", "Клиент", "Итого", "Действия" });
    setupActionColumn(closedOrdersTable_, 6);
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
        ordersPreview_->setPlainText(q(ReportWriter::buildText(cafe_)));
        });
    connect(saveReportButton, &QPushButton::clicked, this, [this]() {
        act([this]() {
            QString file = QFileDialog::getSaveFileName(this, "Сохранить отчёт", "otchet.txt",
                "Текстовые файлы (*.txt)");
            if (file.isEmpty()) return;
            ReportWriter::saveReport(cafe_, toPath(file));
            QMessageBox::information(this, "Готово", "Отчёт сохранён в файл:\n" + file);
            });
        });
    return tab;
}

void MainWindow::showReceipt(int number) {
    auto sameNumber = [number](const Order& o) { return o.number() == number; };
    const Order* order = cafe_.openOrders().findIf(sameNumber);
    if (order == nullptr) order = cafe_.history().findIf(sameNumber);
    if (order == nullptr) return;
    QString where = order->tableName().empty() ? QString("быстрый заказ") : q(order->tableName());
    receiptTitle_->setText("Заказ №" + QString::number(number) + "  ·  " + where + "  ·  " +
        (order->isPaid() ? "оплачен" : "не оплачен"));
    ordersPreview_->setPlainText(q(toText(*order)));
}

bool MainWindow::orderMatchesFilters(const Order& order) const {
    QString number = ordersSearchEdit_->text().trimmed();
    QString date = ordersDateEdit_->text().trimmed();
    if (!number.isEmpty() && !QString::number(order.number()).contains(number)) return false;
    if (!date.isEmpty() && !q(order.dateTime()).contains(date)) return false;
    return true;
}

void MainWindow::refreshOrders() {
    ShiftReport report = cafe_.makeReport();
    ordersSummary_->setText(q("Закрытых: " + std::to_string(report.receiptCount) +
        "     Открытых: " + std::to_string(report.openOrders) +
        "     Выручка: " + formatMoney(report.revenue) +
        "     Скидки: " + formatMoney(report.discountSum) +
        "     Средний заказ: " + formatMoney(report.averageCheck)));

    std::vector<const Order*> shownOpen;
    for (const Order& order : cafe_.openOrders().all())
        if (orderMatchesFilters(order)) shownOpen.push_back(&order);
    openOrdersBox_->setTitle("Открытые заказы (счёт не оплачен): " + QString::number(static_cast<int>(shownOpen.size())) +
        " из " + QString::number(static_cast<int>(cafe_.openOrders().size())));
    openOrdersTable_->setRowCount(0);
    openOrdersTable_->setRowCount(static_cast<int>(shownOpen.size()));
    int row = 0;
    for (const Order* order : shownOpen) {
        int number = order->number();
        std::string tableName = order->tableName();
        openOrdersTable_->setItem(row, 0, cell(QString::number(number)));
        openOrdersTable_->setItem(row, 1, cell(q(tableName)));
        openOrdersTable_->setItem(row, 2, cell(q(order->employeeName())));
        openOrdersTable_->setItem(row, 3, cell(order->customerName().empty() ? QString("-") : q(order->customerName())));
        openOrdersTable_->setItem(row, 4, cell(q(formatMoney(order->total())), true));
        openOrdersTable_->setCellWidget(row, 5, rowButtons({
            { "Открыть", [this, number]() { showReceipt(number); } },
            { "Оплатить счёт", [this, tableName]() { cafe_.payTable(tableName); }, true, false, true }
            }));
        ++row;
    }
    fitActionColumn(openOrdersTable_, 5);

    std::vector<const Order*> shownClosed;
    const std::vector<Order>& closed = cafe_.history().all();
    for (auto it = closed.rbegin(); it != closed.rend(); ++it)
        if (orderMatchesFilters(*it)) shownClosed.push_back(&*it);
    closedOrdersBox_->setTitle("Закрытые заказы (оплачены): " + QString::number(static_cast<int>(shownClosed.size())) +
        " из " + QString::number(static_cast<int>(closed.size())));
    closedOrdersTable_->setRowCount(0);
    closedOrdersTable_->setRowCount(static_cast<int>(shownClosed.size()));
    row = 0;
    for (const Order* order : shownClosed) {
        int number = order->number();
        closedOrdersTable_->setItem(row, 0, cell(QString::number(number)));
        closedOrdersTable_->setItem(row, 1, cell(order->tableName().empty() ? QString("Быстрый") : q(order->tableName())));
        closedOrdersTable_->setItem(row, 2, cell(q(order->dateTime())));
        closedOrdersTable_->setItem(row, 3, cell(q(order->employeeName())));
        closedOrdersTable_->setItem(row, 4, cell(order->customerName().empty() ? QString("-") : q(order->customerName())));
        closedOrdersTable_->setItem(row, 5, cell(q(formatMoney(order->total())), true));
        closedOrdersTable_->setCellWidget(row, 6, rowButtons({
            { "Открыть", [this, number]() { showReceipt(number); } },
            { "Сохранить в .txt", [this, number]() {
                const Order* found = cafe_.history().findIf(
                    [number](const Order& o) { return o.number() == number; });
                if (found == nullptr) throw NotFoundError("Заказ не найден");
                QString file = QFileDialog::getSaveFileName(
                    this, "Сохранить чек", QString("chek_%1.txt").arg(number),
                    "Текстовые файлы (*.txt)");
                if (file.isEmpty()) return;
                ReportWriter::saveReceipt(*found, toPath(file));
                QMessageBox::information(this, "Готово", "Чек сохранён в файл:\n" + file);
            } }
            }));
        ++row;
    }
    fitActionColumn(closedOrdersTable_, 6);
}

QWidget* MainWindow::buildComboTab() {
    auto* tab = new QWidget;
    auto* layout = new QVBoxLayout(tab);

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
        later([this, dishName]() { showDishPopularityInfo(dishName); });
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
    setupTable(comboSuggestionsTable_, { "Блюда", "Чеков", "Популярность", "Действия" });
    comboSuggestionsTable_->setWordWrap(true);
    comboSuggestionsTable_->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    comboSuggestionsTable_->verticalHeader()->setMinimumSectionSize(48);
    comboSuggestionsTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    comboSuggestionsTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    comboSuggestionsTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    setupActionColumn(comboSuggestionsTable_, 3);
    suggestLayout->addWidget(comboSuggestionsEmpty_);
    suggestLayout->addWidget(comboSuggestionsTable_, 1);
    rightSplitter->addWidget(suggestBox);

    connect(comboSuggestionsTable_, &QTableWidget::cellClicked, this, [this](int row, int column) {
        if (column == 3) return;
        later([this, row]() { showSuggestionInfo(row); });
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
        act([this]() { createComboDialog(); });
        });

    savedCombosEmpty_ = new QLabel("Сохранённых комбо-наборов пока нет. Создайте набор из рекомендаций выше или кнопкой «+ Создать комбо».");
    savedCombosEmpty_->setWordWrap(true);
    savedCombosEmpty_->setProperty("role", "info");
    savedCombosTable_ = new QTableWidget;
    setupTable(savedCombosTable_, { "Название", "Состав", "Без скидки", "Скидка", "Со скидкой", "Действия" });
    savedCombosTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    savedCombosTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    savedCombosTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    setupActionColumn(savedCombosTable_, 5);
    savedLayout->addWidget(savedCombosEmpty_);
    savedLayout->addWidget(savedCombosTable_, 1);
    rightSplitter->addWidget(savedBox);

    rightSplitter->setStretchFactor(0, 3);
    rightSplitter->setStretchFactor(1, 2);
    mainSplitter->addWidget(rightSplitter);
    mainSplitter->setStretchFactor(0, 1);
    mainSplitter->setStretchFactor(1, 3);
    layout->addWidget(mainSplitter, 1);

    return tab;
}

void MainWindow::showDishPopularityInfo(const std::string& dishName) {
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

    QString text = "Блюдо: " + q(found->dishName) + "\n";
    text += "Продано порций: " + QString::number(found->portionsSold) + "\n";
    text += "Чеков с этим блюдом: " + QString::number(found->receiptCount) +
        " из " + QString::number(lastAnalysis_.analyzedReceipts) +
        " (" + QString::number(share, 'f', 0) + "% всех чеков)\n";

    const Dish* menuDish = cafe_.findDish(dishName);
    if (menuDish != nullptr) {
        text += "Текущая цена в меню: " + q(formatMoney(menuDish->price()));
        if (menuDish->isStopped()) text += " (в стоп-листе)";
        text += "\n";
    }
    else {
        text += "Статус в меню: удалено из текущего меню\n";
    }

    QStringList pairs;
    for (const ComboSuggestion& s : lastAnalysis_.suggestions) {
        if (std::find(s.dishNames.begin(), s.dishNames.end(), dishName) != s.dishNames.end()) {
            pairs << "  • " + q(s.dishesText()) + " (" + QString::number(s.coPurchaseCount) + " чек.)";
            if (pairs.size() >= 4) break;
        }
    }
    if (!pairs.isEmpty()) {
        text += "\nЧасто заказывают в сочетании:\n" + pairs.join("\n");
    }

    QMessageBox::information(this, q("Статистика блюда «" + dishName + "»"), text);
}

void MainWindow::showSuggestionInfo(int index) {
    if (index < 0 || index >= static_cast<int>(lastAnalysis_.suggestions.size())) return;
    const ComboSuggestion& s = lastAnalysis_.suggestions[static_cast<std::size_t>(index)];

    double rawSum = 0.0;
    bool allExist = true;
    QStringList dishLines;
    for (const std::string& dishName : s.dishNames) {
        const Dish* dish = cafe_.findDish(dishName);
        if (dish != nullptr) {
            rawSum += dish->price();
            dishLines << "  • " + q(dishName) + " — " + q(formatMoney(dish->price()));
        }
        else {
            allExist = false;
            dishLines << "  • " + q(dishName) + " — нет в текущем меню";
        }
    }

    double shareAll = lastAnalysis_.analyzedReceipts > 0
        ? (100.0 * s.coPurchaseCount / lastAnalysis_.analyzedReceipts)
        : 0.0;

    QString text;
    text += "Размер набора: " + QString::number(static_cast<int>(s.dishNames.size())) + " блюда\n";
    text += "Состав:\n" + dishLines.join("\n") + "\n";
    if (allExist) {
        text += "Сумма по текущим ценам (без скидки): " + q(formatMoney(rawSum)) + "\n";
    }
    text += "\nСовместных покупок: " + QString::number(s.coPurchaseCount) +
        " из " + QString::number(lastAnalysis_.analyzedReceipts) +
        " чеков (" + QString::number(shareAll, 'f', 0) + "% всех чеков)\n";
    text += "Популярность сочетания: " + q(s.popularityLabel) + "\n";

    text += "\nЧастота совместной покупки по каждому блюду:\n";
    for (const auto& freq : s.dishFrequencies) {
        text += "  • в " + QString::number(freq.second, 'f', 0) +
            "% чеков, где брали «" + q(freq.first) + "»\n";
    }

    QMessageBox::information(this, "Подробнее о предлагаемом комбо", text);
}

bool MainWindow::askCombo(const QString& title, QString& name,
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

    QStringList missing;
    for (const std::string& dishName : dishNames) {
        if (cafe_.findDish(dishName) == nullptr) missing << q(dishName);
    }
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
    for (const auto& category : cafe_.categories().all()) {
        if (category.name() == Cafe::COMBO_CATEGORY) continue;
        for (const auto& dish : category.dishes()) {
            QString itemText = q(dish.name() + "  —  " + formatMoney(dish.price()) +
                "  (" + category.name() + ")");
            auto* item = new QListWidgetItem(itemText, dishesList);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            bool checked = std::find(dishNames.begin(), dishNames.end(), dish.name()) != dishNames.end();
            item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
            item->setData(Qt::UserRole, q(dish.name()));
            item->setData(Qt::UserRole + 1, dish.price());
        }
    }
    layout->addWidget(dishesList, 1);

    connect(filterEdit, &QLineEdit::textChanged, &dialog, [dishesList](const QString& text) {
        QString query = text.trimmed();
        for (int i = 0; i < dishesList->count(); ++i) {
            QListWidgetItem* item = dishesList->item(i);
            bool visible = query.isEmpty() || item->text().contains(query, Qt::CaseInsensitive);
            item->setHidden(!visible);
        }
        });

    auto* priceCard = new QLabel(&dialog);
    priceCard->setProperty("role", "totalCard");
    priceCard->setTextFormat(Qt::RichText);
    layout->addWidget(priceCard);

    auto updatePrices = [dishesList, discountBox, priceCard]() {
        double rawSum = 0.0;
        int count = 0;
        for (int i = 0; i < dishesList->count(); ++i) {
            QListWidgetItem* item = dishesList->item(i);
            if (item->checkState() == Qt::Checked) {
                rawSum += item->data(Qt::UserRole + 1).toDouble();
                ++count;
            }
        }
        double discounted = std::round(rawSum * (100 - discountBox->value())) / 100.0;
        priceCard->setText(
            "<span style='font-size:10pt'>Выбрано блюд: " + QString::number(count) +
            "&nbsp;&nbsp;&nbsp;&nbsp;Первоначальная стоимость: " + q(formatMoney(rawSum)) +
            "&nbsp;&nbsp;&nbsp;&nbsp;Скидка: " + QString::number(discountBox->value()) + "%</span><br>" +
            "<span style='font-size:14pt; font-weight:bold; color:" + QString(Theme::accent) +
            "'>Итоговая стоимость комбо: " + q(formatMoney(discounted)) + "</span>");
        };
    updatePrices();
    connect(dishesList, &QListWidget::itemChanged, &dialog, [&updatePrices](QListWidgetItem*) { updatePrices(); });
    connect(discountBox, qOverload<int>(&QSpinBox::valueChanged), &dialog, [&updatePrices](int) { updatePrices(); });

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
        selected.clear();
        for (int i = 0; i < dishesList->count(); ++i) {
            QListWidgetItem* item = dishesList->item(i);
            if (item->checkState() == Qt::Checked) {
                selected.push_back(item->data(Qt::UserRole).toString().toStdString());
            }
        }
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

void MainWindow::createComboDialog(const std::vector<std::string>& initialDishes,
    const QString& suggestedName) {
    if (!cafe_.isAdmin())
        throw AccessDeniedError("Создавать комбо может только администратор");

    QString baseName = suggestedName.isEmpty()
        ? "Комбо " + QString::number(static_cast<int>(cafe_.combos().size()) + 1)
        : suggestedName;
    QString name = baseName;
    int suffix = 2;
    while (cafe_.findCombo(name.toStdString()) != nullptr) {
        name = baseName + " (" + QString::number(suffix++) + ")";
    }

    std::vector<std::string> dishNames = initialDishes;
    int discount = 10;
    if (!askCombo("Создание комбо-набора", name, dishNames, discount)) return;
    cafe_.addCombo(Combo(name.toStdString(), dishNames, discount));
}

void MainWindow::editComboDialog(const std::string& comboName) {
    if (!cafe_.isAdmin())
        throw AccessDeniedError("Изменять комбо может только администратор");

    const Combo* existing = cafe_.findCombo(comboName);
    if (existing == nullptr) throw NotFoundError("Комбо «" + comboName + "» не найдено");
    QString name = q(existing->name());
    std::vector<std::string> dishNames = existing->dishNames();
    int discount = existing->discountPercent();
    if (!askCombo("Редактирование комбо", name, dishNames, discount)) return;
    cafe_.editCombo(comboName, Combo(name.toStdString(), dishNames, discount));
}

void MainWindow::populatePopularityList() {
    bool hasDishes = !lastAnalysis_.dishPopularity.empty();
    dishPopularityHint_->setVisible(hasDishes);
    dishPopularityEmpty_->setVisible(!hasDishes);
    dishPopularityList_->setVisible(hasDishes);
    dishPopularityList_->clear();
    for (const DishPopularity& item : lastAnalysis_.dishPopularity) {
        auto* listItem = new QListWidgetItem(q(item.dishName), dishPopularityList_);
        listItem->setData(Qt::UserRole, q(item.dishName));
    }
}

void MainWindow::populateComboSuggestions(bool admin) {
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
        comboSuggestionsTable_->setItem(row, 0, cell(q(s.dishesText())));
        comboSuggestionsTable_->setItem(row, 1, cell(QString::number(s.coPurchaseCount), true));

        auto* popItem = cell(q(s.popularityLabel));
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
        QString suggestedName = "Комбо: " + q(s.dishesText());
        comboSuggestionsTable_->setCellWidget(row, 3, rowButtons({
            { "Создать комбо", [this, dishes, suggestedName]() {
                createComboDialog(dishes, suggestedName);
            }, admin, false, true }
            }));
        ++row;
    }
    comboSuggestionsTable_->resizeColumnToContents(1);
    comboSuggestionsTable_->resizeColumnToContents(2);
    fitActionColumn(comboSuggestionsTable_, 3);
}

void MainWindow::populateSavedCombos(bool admin) {
    bool hasSaved = !cafe_.combos().empty();
    savedCombosEmpty_->setVisible(!hasSaved);
    savedCombosTable_->setVisible(hasSaved);
    savedCombosTable_->setRowCount(0);
    if (!hasSaved) return;

    savedCombosTable_->setRowCount(static_cast<int>(cafe_.combos().size()));
    int row = 0;
    for (const Combo& combo : cafe_.combos().all()) {
        std::string name = combo.name();
        double orig = cafe_.comboOriginalPrice(combo);
        double fin = cafe_.comboFinalPrice(combo);
        savedCombosTable_->setItem(row, 0, cell(q(name)));
        savedCombosTable_->setItem(row, 1, cell(q(combo.dishesText())));
        savedCombosTable_->setItem(row, 2, cell(q(formatMoney(orig)), true));
        savedCombosTable_->setItem(row, 3, cell(QString::number(combo.discountPercent()) + "%", true));
        savedCombosTable_->setItem(row, 4, cell(q(formatMoney(fin)), true));
        savedCombosTable_->setCellWidget(row, 5, rowButtons({
            { "Изменить", [this, name]() { editComboDialog(name); }, admin },
            { "Удалить", [this, name]() {
                if (!confirm(this, "Удалить комбо «" + q(name) + "»?")) return;
                cafe_.removeCombo(name);
            }, admin, true }
            }));
        ++row;
    }
    fitActionColumn(savedCombosTable_, 5);
}

void MainWindow::refreshComboTab() {
    bool admin = cafe_.isAdmin();
    comboNotice_->setVisible(!admin);
    addComboButton_->setEnabled(admin);

    lastAnalysis_ = cafe_.analyzeSales(2);
    comboSummary_->setText(
        "Проанализировано завершённых чеков: " + QString::number(lastAnalysis_.analyzedReceipts) +
        "     Блюд участвовало в продажах: " + QString::number(lastAnalysis_.participatingDishes) +
        "     Найдено сочетаний (от 2 чеков): " + QString::number(lastAnalysis_.foundCombinations));

    populatePopularityList();
    populateComboSuggestions(admin);
    populateSavedCombos(admin);
}