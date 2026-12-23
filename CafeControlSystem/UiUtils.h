#pragma once
#include <QColor>
#include <QObject>
#include <QString>
#include <QStringList>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

class Cafe;
class QDialog;
class QEvent;
class QFormLayout;
class QFrame;
class QLabel;
class QPushButton;
class QTableWidget;
class QTableWidgetItem;
class QWidget;

struct RowButton {
    QString text;
    std::function<void()> action;
    bool enabled = true;
    bool danger = false;
    bool primary = false;
};

struct UiCallbacks {
    std::function<void(const std::function<void()>&)> act;
    std::function<void(const std::function<void()>&)> later;
};

struct DishFormData {
    QString name;
    double price = 0.0;
    int portions = 10;
    int amount = 0;
    QString unit = "г";
    bool madeToOrder = false;
    QString ingredients;
};

class TableDropFilter : public QObject {
public:
    TableDropFilter(QObject* parent, std::function<void(const QString&, bool)> onDropped);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    std::function<void(const QString&, bool)> onDropped_;
};

namespace UiUtils {

    QString q(const std::string& s);
    std::filesystem::path toPath(const QString& s);
    bool confirm(QWidget* parent, const QString& text);
    void setupTable(QTableWidget* t, const QStringList& headers);
    void setupActionColumn(QTableWidget* t, int column);
    void fitActionColumn(QTableWidget* t, int column);
    void prepareForm(QDialog& dialog, QFormLayout* form, int minWidth);
    QTableWidgetItem* cell(const QString& text, bool alignRight = false);
    QFrame* makeTopBar(QPushButton*& backButton, QLabel*& title, const QString& titleText);
    QWidget* rowButtons(const std::vector<RowButton>& buttons, const UiCallbacks& callbacks);
    QWidget* stepper(int value, const std::function<void()>& onMinus,
        const std::function<void()>& onPlus, const UiCallbacks& callbacks);
    bool askPerson(QWidget* parent, const QString& title, QString& surname, QString& name,
        QString& phone, bool phoneEditable);
    bool askDish(QWidget* parent, const QString& title, bool isNew, DishFormData& data);
    QColor categoryColor(const Cafe& cafe, const std::string& categoryName);
    void chooseEmployeeDialog(QWidget* parent, Cafe& cafe, const std::string& phone);

}