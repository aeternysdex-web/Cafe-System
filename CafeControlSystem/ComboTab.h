#pragma once
#include <QString>
#include <QWidget>
#include <string>
#include <vector>
#include "Combo.h"
#include "UiUtils.h"

class Cafe;
class QLabel;
class QListWidget;
class QPushButton;
class QTableWidget;

class ComboTab : public QWidget {
public:
    ComboTab(Cafe& cafe, const UiCallbacks& callbacks, QWidget* parent = nullptr);

    void refresh();
    void editComboDialog(const std::string& comboName);

private:
    void buildUi();
    void createComboDialog(const std::vector<std::string>& initialDishes = {},
        const QString& suggestedName = QString());
    void showDishPopularityInfo(const std::string& dishName) const;
    void showSuggestionInfo(int index) const;
    bool askCombo(const QString& title, QString& name,
        std::vector<std::string>& dishNames, int& discountPercent);
    void populatePopularityList();
    void populateComboSuggestions(bool admin);
    void populateSavedCombos(bool admin);

    Cafe& cafe_;
    UiCallbacks callbacks_;
    QLabel* comboNotice_ = nullptr;
    QLabel* comboSummary_ = nullptr;
    QLabel* dishPopularityHint_ = nullptr;
    QLabel* dishPopularityEmpty_ = nullptr;
    QListWidget* dishPopularityList_ = nullptr;
    QLabel* comboSuggestionsHint_ = nullptr;
    QLabel* comboSuggestionsEmpty_ = nullptr;
    QTableWidget* comboSuggestionsTable_ = nullptr;
    QPushButton* addComboButton_ = nullptr;
    QLabel* savedCombosEmpty_ = nullptr;
    QTableWidget* savedCombosTable_ = nullptr;
    SalesAnalysis lastAnalysis_;
};