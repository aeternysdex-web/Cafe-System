#include "Combo.h"
#include <algorithm>
#include <cmath>
#include "Exceptions.h"
#include "Utils.h"

namespace {

    std::vector<std::string> cleanComboDishes(const std::vector<std::string>& list) {
        std::vector<std::string> result;
        for (const auto& raw : list) {
            std::string text = trim(raw);
            if (text.empty()) continue;
            checkText(text, "Блюдо в комбо");
            if (std::find(result.begin(), result.end(), text) != result.end())
                throw ValidationError("Блюдо «" + text + "» указано в комбо дважды");
            result.push_back(text);
        }
        if (result.size() < 2)
            throw ValidationError("Комбо должно содержать не менее двух разных блюд");
        return result;
    }

    std::string joinNames(const std::vector<std::string>& names) {
        std::string text;
        for (std::size_t i = 0; i < names.size(); ++i) {
            if (i > 0) text += ", ";
            text += names[i];
        }
        return text;
    }

}

Combo::Combo(const std::string& name, const std::vector<std::string>& dishNames, int discountPercent)
    : name_(trim(name)), discountPercent_(discountPercent) {
    checkText(name, "Название комбо");
    if (discountPercent < 0 || discountPercent > 99)
        throw ValidationError("Скидка комбо должна быть от 0 до 99%");
    dishNames_ = cleanComboDishes(dishNames);
}

std::string Combo::dishesText() const {
    return joinNames(dishNames_);
}

void Combo::renameDish(const std::string& oldName, const std::string& newName) {
    for (auto& dishName : dishNames_) {
        if (dishName == oldName) dishName = newName;
    }
}

std::string ComboSuggestion::dishesText() const {
    return joinNames(dishNames);
}

std::string ComboSuggestion::frequenciesText() const {
    std::string text;
    for (std::size_t i = 0; i < dishFrequencies.size(); ++i) {
        if (i > 0) text += ", ";
        auto pct = static_cast<int>(std::round(dishFrequencies[i].second));
        text += "в " + std::to_string(pct) + "% чеков с «" + dishFrequencies[i].first + "»";
    }
    return text;
}