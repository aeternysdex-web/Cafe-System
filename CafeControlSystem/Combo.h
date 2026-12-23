#pragma once
#include <string>
#include <utility>
#include <vector>

class Combo {
public:
    Combo(const std::string& name, const std::vector<std::string>& dishNames, int discountPercent);

    const std::string& name() const { return name_; }
    const std::vector<std::string>& dishNames() const { return dishNames_; }
    int discountPercent() const { return discountPercent_; }

    std::string dishesText() const;
    void renameDish(const std::string& oldName, const std::string& newName);

    friend bool operator==(const Combo& a, const Combo& b) { return a.name_ == b.name_; }

private:
    std::string name_;
    std::vector<std::string> dishNames_;
    int discountPercent_;
};

struct DishPopularity {
    std::string dishName;
    int portionsSold = 0;
    int receiptCount = 0;
};

struct ComboSuggestion {
    std::vector<std::string> dishNames;
    int coPurchaseCount = 0;
    std::vector<std::pair<std::string, double>> dishFrequencies;
    double averageFrequency = 0.0;
    std::string popularityLabel;

    std::string dishesText() const;
    std::string frequenciesText() const;
};

struct SalesAnalysis {
    int analyzedReceipts = 0;
    int participatingDishes = 0;
    int foundCombinations = 0;
    std::vector<DishPopularity> dishPopularity;
    std::vector<ComboSuggestion> suggestions;
};