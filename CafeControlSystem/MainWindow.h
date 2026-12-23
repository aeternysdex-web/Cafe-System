#pragma once
#include <QMainWindow>
#include <filesystem>
#include <functional>
#include "Cafe.h"

class QCloseEvent;
class QStackedWidget;
class QTabWidget;
class QWidget;
class TablesPage;
class OrderPage;
class MenuTab;
class CustomersTab;
class StaffTab;
class TablesTab;
class OrdersTab;
class ComboTab;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void buildScreens();
    QWidget* buildSettingsPage();
    void buildFileMenu();

    void refreshAll();
    void refreshSettingsAccess();
    void saveData(const std::filesystem::path& path) const;
    void loadData(const std::filesystem::path& path);
    void selectFirstRegularEmployee();

    void later(const std::function<void()>& action) const;
    void act(const std::function<void()>& action);
    bool run(const std::function<void()>& action);

    Cafe cafe_;
    std::filesystem::path dataPath_{ "cafe_data.txt" };

    QStackedWidget* screens_;
    QTabWidget* settingsTabs_ = nullptr;
    TablesPage* tablesPage_ = nullptr;
    OrderPage* orderPage_ = nullptr;
    MenuTab* menuTab_ = nullptr;
    CustomersTab* customersTab_ = nullptr;
    StaffTab* staffTab_ = nullptr;
    TablesTab* tablesTab_ = nullptr;
    OrdersTab* ordersTab_ = nullptr;
    ComboTab* comboTab_ = nullptr;
};