#include "MainWindow.h"

#include <QAction>
#include <QCloseEvent>
#include <QFileDialog>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <new>

#include "AdminTabs.h"
#include "ComboTab.h"
#include "Exceptions.h"
#include "Logger.h"
#include "MenuTab.h"
#include "OrderPage.h"
#include "Storage.h"
#include "TablesPage.h"
#include "UiUtils.h"

namespace {

    constexpr int kTablesScreen = 0;
    constexpr int kOrderScreen = 1;
    constexpr int kSettingsScreen = 2;

    constexpr int kMenuTab = 0;
    constexpr int kStaffTab = 1;
    constexpr int kTablesTab = 3;

}

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent), screens_(new QStackedWidget) {
    setWindowTitle("Система управления кафе");

    buildScreens();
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
                UiUtils::q(e.what()) + "\n\nЗапущен демонстрационный набор данных.");
        }
    }
    selectFirstRegularEmployee();
    Logger::write("Программа запущена");
    refreshAll();
}

void MainWindow::buildScreens() {
    UiCallbacks callbacks{
        [this](const std::function<void()>& action) { act(action); },
        [this](const std::function<void()>& action) { later(action); }
    };

    TablesPageActions tableActions{
        [this]() { screens_->setCurrentIndex(kSettingsScreen); },
        [this](const std::string& tableName) {
            orderPage_->openNew(tableName);
            screens_->setCurrentIndex(kOrderScreen);
        },
        [this](const std::string& tableName) {
            orderPage_->openEdit(tableName);
            screens_->setCurrentIndex(kOrderScreen);
        }
    };

    tablesPage_ = new TablesPage(cafe_, callbacks, tableActions, this);
    orderPage_ = new OrderPage(cafe_, callbacks, [this]() {
        screens_->setCurrentIndex(kTablesScreen);
        }, this);

    screens_->addWidget(tablesPage_);
    screens_->addWidget(orderPage_);
    screens_->addWidget(buildSettingsPage());
}

QWidget* MainWindow::buildSettingsPage() {
    UiCallbacks callbacks{
        [this](const std::function<void()>& action) { act(action); },
        [this](const std::function<void()>& action) { later(action); }
    };

    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);

    QPushButton* backButton = nullptr;
    QLabel* title = nullptr;
    layout->addWidget(UiUtils::makeTopBar(backButton, title, "Настройки"));
    connect(backButton, &QPushButton::clicked, this, [this]() {
        act([this]() { screens_->setCurrentIndex(kTablesScreen); });
        });

    menuTab_ = new MenuTab(cafe_, callbacks, [this](const std::string& comboName) {
        comboTab_->editComboDialog(comboName);
        }, this);
    staffTab_ = new StaffTab(cafe_, callbacks, this);
    customersTab_ = new CustomersTab(cafe_, callbacks, this);
    tablesTab_ = new TablesTab(cafe_, callbacks, this);
    ordersTab_ = new OrdersTab(cafe_, callbacks, this);
    comboTab_ = new ComboTab(cafe_, callbacks, this);

    settingsTabs_ = new QTabWidget;
    settingsTabs_->addTab(menuTab_, "Меню");
    settingsTabs_->addTab(staffTab_, "Сотрудники");
    settingsTabs_->addTab(customersTab_, "Клиенты");
    settingsTabs_->addTab(tablesTab_, "Столы");
    settingsTabs_->addTab(ordersTab_, "Заказы");
    settingsTabs_->addTab(comboTab_, "Комбо и аналитика");
    layout->addWidget(settingsTabs_, 1);
    return page;
}

void MainWindow::selectFirstRegularEmployee() {
    for (const auto& employee : cafe_.staff().all().all()) {
        if (!employee->isAdmin()) {
            try {
                cafe_.selectEmployee(employee->phone());
            }
            catch (const CafeError& e) {
                Logger::write(std::string("Не удалось выбрать сотрудника по умолчанию: ") + e.what());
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
        QMessageBox::warning(this, "Не удалось сохранить данные", UiUtils::q(e.what()));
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
            saveData(UiUtils::toPath(file));
            QMessageBox::information(this, "Сохранено", "Данные сохранены в файл:\n" + file);
            });
        });

    QAction* load = menu->addAction("Загрузить данные...");
    connect(load, &QAction::triggered, this, [this]() {
        act([this]() {
            QString file = QFileDialog::getOpenFileName(this, "Загрузить данные", "cafe_data.txt",
                "Текстовые файлы (*.txt)");
            if (file.isEmpty()) return;
            if (!UiUtils::confirm(this, "Текущие данные будут заменены данными из файла. Продолжить?")) return;
            loadData(UiUtils::toPath(file));
            QMessageBox::information(this, "Загружено", "Данные загружены из файла:\n" + file);
            });
        });

    menu->addSeparator();
    QAction* quit = menu->addAction("Выход");
    connect(quit, &QAction::triggered, this, [this]() { close(); });
}

void MainWindow::saveData(const std::filesystem::path& path) const {
    DataStorage::save(cafe_, path);
    Logger::write("Данные сохранены в файл");
}

void MainWindow::loadData(const std::filesystem::path& path) {
    DataStorage::load(cafe_, path);
    menuTab_->resetSelection();
    orderPage_->clearSearchState();
    screens_->setCurrentIndex(kTablesScreen);
    selectFirstRegularEmployee();
}

bool MainWindow::run(const std::function<void()>& action) {
    bool ok = false;
    try {
        action();
        ok = true;
    }
    catch (const AccessDeniedError& e) {
        Logger::write(std::string("Нет доступа: ") + e.what());
        QMessageBox::warning(this, "Нет доступа", UiUtils::q(e.what()));
    }
    catch (const RuleViolationError& e) {
        Logger::write(std::string("Нарушено правило: ") + e.what());
        QMessageBox::warning(this, "Так сделать нельзя", UiUtils::q(e.what()));
    }
    catch (const NotFoundError& e) {
        Logger::write(std::string("Не найдено: ") + e.what());
        QMessageBox::warning(this, "Не найдено", UiUtils::q(e.what()));
    }
    catch (const DuplicateError& e) {
        Logger::write(std::string("Дубликат: ") + e.what());
        QMessageBox::warning(this, "Уже существует", UiUtils::q(e.what()));
    }
    catch (const ValidationError& e) {
        Logger::write(std::string("Некорректные данные: ") + e.what());
        QMessageBox::warning(this, "Некорректные данные", UiUtils::q(e.what()));
    }
    catch (const FileError& e) {
        Logger::write(std::string("Ошибка файла: ") + e.what());
        QMessageBox::critical(this, "Ошибка работы с файлом", UiUtils::q(e.what()));
    }
    catch (const CafeError& e) {
        Logger::write(std::string("Ошибка: ") + e.what());
        QMessageBox::critical(this, "Ошибка", UiUtils::q(e.what()));
    }
    catch (const std::filesystem::filesystem_error& e) {
        Logger::write(std::string("Ошибка файловой системы: ") + e.what());
        QMessageBox::critical(this, "Ошибка файловой системы", UiUtils::q(e.what()));
    }
    catch (const std::bad_alloc&) {
        Logger::write("Недостаточно памяти");
        QMessageBox::critical(this, "Ошибка памяти", "Недостаточно памяти для выполнения операции");
    }
    refreshAll();
    return ok;
}

void MainWindow::later(const std::function<void()>& action) const {
    QTimer::singleShot(0, this, action);
}

void MainWindow::act(const std::function<void()>& action) {
    later([this, action]() { run(action); });
}

void MainWindow::refreshSettingsAccess() {
    bool admin = cafe_.staff().isAdmin();
    settingsTabs_->setTabVisible(kStaffTab, admin);
    settingsTabs_->setTabVisible(kTablesTab, admin);
    int current = settingsTabs_->currentIndex();
    if (!admin && (current == kStaffTab || current == kTablesTab))
        settingsTabs_->setCurrentIndex(kMenuTab);
}

void MainWindow::refreshAll() {
    tablesPage_->refresh();
    orderPage_->refresh();
    refreshSettingsAccess();
    menuTab_->refresh();
    customersTab_->refresh();
    staffTab_->refresh();
    tablesTab_->refresh();
    ordersTab_->refresh();
    comboTab_->refresh();
}