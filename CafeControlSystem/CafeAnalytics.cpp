#include "CafeAnalytics.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <map>
#include <set>
#include "Cafe.h"

namespace {

    void addTriplesFrom(const std::vector<std::string>& sorted, std::size_t first, std::size_t second,
        std::map<std::vector<std::string>, int>& comboCounts) {
        for (std::size_t k = second + 1; k < sorted.size(); ++k) {
            ++comboCounts[{ sorted[first], sorted[second], sorted[k] }];
        }
    }

    void addOrderCombinations(const std::vector<std::string>& sorted,
        std::map<std::vector<std::string>, int>& comboCounts) {
        for (std::size_t i = 0; i < sorted.size(); ++i) {
            for (std::size_t j = i + 1; j < sorted.size(); ++j) {
                ++comboCounts[{ sorted[i], sorted[j] }];
                addTriplesFrom(sorted, i, j, comboCounts);
            }
        }
    }

    std::vector<DishPopularity> buildDishPopularity(
        const std::map<std::string, int, std::less<>>& portionsByDish,
        const std::map<std::string, int, std::less<>>& receiptsByDish) {
        std::vector<DishPopularity> popularity;
        for (const auto& [dishName, portions] : portionsByDish) {
            DishPopularity stat;
            stat.dishName = dishName;
            stat.portionsSold = portions;
            auto it = receiptsByDish.find(dishName);
            stat.receiptCount = (it != receiptsByDish.end()) ? it->second : 0;
            popularity.push_back(stat);
        }
        std::sort(popularity.begin(), popularity.end(),
            [](const DishPopularity& a, const DishPopularity& b) {
                if (a.receiptCount != b.receiptCount) return a.receiptCount > b.receiptCount;
                if (a.portionsSold != b.portionsSold) return a.portionsSold > b.portionsSold;
                return a.dishName < b.dishName;
            });
        return popularity;
    }

    std::string classifyPopularity(int coPurchaseCount, double averageFrequency) {
        if (averageFrequency >= 60.0 || (coPurchaseCount >= 5 && averageFrequency >= 40.0)) {
            return "Высокая";
        }
        if (averageFrequency >= 35.0 || coPurchaseCount >= 3) {
            return "Средняя";
        }
        return "Базовая";
    }

    ComboSuggestion buildSuggestion(const std::vector<std::string>& dishNames, int coPurchaseCount,
        const std::map<std::string, int, std::less<>>& receiptsByDish) {
        ComboSuggestion suggestion;
        suggestion.dishNames = dishNames;
        suggestion.coPurchaseCount = coPurchaseCount;
        double freqSum = 0.0;
        for (const std::string& dishName : dishNames) {
            auto it = receiptsByDish.find(dishName);
            int dishReceipts = (it != receiptsByDish.end()) ? it->second : 0;
            double freq = dishReceipts > 0 ? (100.0 * coPurchaseCount / dishReceipts) : 0.0;
            suggestion.dishFrequencies.emplace_back(dishName, freq);
            freqSum += freq;
        }
        suggestion.averageFrequency = dishNames.empty()
            ? 0.0
            : freqSum / static_cast<double>(dishNames.size());
        suggestion.popularityLabel = classifyPopularity(coPurchaseCount, suggestion.averageFrequency);
        return suggestion;
    }

}

SalesAnalysis CafeAnalytics::analyzeSales(const Cafe& cafe, int minReceipts) {
    SalesAnalysis result;
    const auto& orders = cafe.orders().history().all();
    result.analyzedReceipts = static_cast<int>(orders.size());
    if (orders.empty()) return result;

    std::map<std::string, int, std::less<>> portionsByDish;
    std::map<std::string, int, std::less<>> receiptsByDish;
    std::map<std::vector<std::string>, int> comboCounts;

    for (const Order& order : orders) {
        std::set<std::string, std::less<>> uniqueDishes;
        for (const OrderLine& line : order.lines()) {
            portionsByDish[line.dishName()] += line.quantity();
            uniqueDishes.insert(line.dishName());
        }
        for (const std::string& dishName : uniqueDishes) {
            ++receiptsByDish[dishName];
        }
        std::vector<std::string> sorted(uniqueDishes.begin(), uniqueDishes.end());
        addOrderCombinations(sorted, comboCounts);
    }

    result.participatingDishes = static_cast<int>(receiptsByDish.size());
    result.dishPopularity = buildDishPopularity(portionsByDish, receiptsByDish);

    for (const auto& entry : comboCounts) {
        if (entry.second < minReceipts) continue;
        result.suggestions.push_back(buildSuggestion(entry.first, entry.second, receiptsByDish));
    }

    std::sort(result.suggestions.begin(), result.suggestions.end(),
        [](const ComboSuggestion& a, const ComboSuggestion& b) {
            if (a.coPurchaseCount != b.coPurchaseCount) return a.coPurchaseCount > b.coPurchaseCount;
            if (std::abs(a.averageFrequency - b.averageFrequency) > 0.01)
                return a.averageFrequency > b.averageFrequency;
            if (a.dishNames.size() != b.dishNames.size())
                return a.dishNames.size() < b.dishNames.size();
            return a.dishNames < b.dishNames;
        });

    result.foundCombinations = static_cast<int>(result.suggestions.size());
    return result;
}

std::vector<const Person*> CafeAnalytics::allPeople(const Cafe& cafe) {
    std::vector<const Person*> people;
    for (const auto& employee : cafe.staff().all().all()) people.push_back(employee.get());
    for (const auto& customer : cafe.customers().all().all()) people.push_back(&customer);
    return people;
}

ShiftReport CafeAnalytics::makeReport(const Cafe& cafe) {
    const std::vector<Order>& orders = cafe.orders().history().all();
    ShiftReport report;

    report.revenue = sumBy(orders, [](const Order& o) { return o.total(); });
    report.discountSum = sumBy(orders, [](const Order& o) { return o.discountAmount(); });
    report.receiptCount = static_cast<int>(orders.size());
    report.openOrders = static_cast<int>(cafe.orders().openOrders().size());

    if (!orders.empty()) {
        report.averageCheck = report.revenue / report.receiptCount;
        report.maxCheck = std::max_element(orders.begin(), orders.end())->total();
        report.minCheck = std::min_element(orders.begin(), orders.end())->total();
    }

    for (const auto& employee : cafe.staff().all().all()) {
        auto isHis = [&employee](const Order& o) { return o.employeePhone() == employee->phone(); };
        EmployeeStat stat;
        stat.name = employee->fullName();
        stat.receipts = countIf(orders, isHis);
        stat.revenue = sumBy(orders, [](const Order& o) { return o.total(); }, isHis);
        report.employees.push_back(stat);
    }

    std::map<std::string, int, std::less<>> sold;
    for (const auto& order : orders)
        for (const auto& line : order.lines())
            sold[line.dishName()] += line.quantity();
    report.topDishes.assign(sold.begin(), sold.end());
    std::sort(report.topDishes.begin(), report.topDishes.end(),
        [](const std::pair<std::string, int>& a, const std::pair<std::string, int>& b) {
            if (a.second != b.second) return a.second > b.second;
            return a.first < b.first;
        });
    if (report.topDishes.size() > 5) report.topDishes.resize(5);

    std::for_each(cafe.customers().all().all().begin(), cafe.customers().all().all().end(),
        [&report](const Customer& c) { ++report.customersByDiscount[c.discountPercent()]; });

    for (const auto& category : cafe.menu().categories().all())
        report.stoppedDishes += static_cast<int>(std::count_if(
            category.dishes().begin(), category.dishes().end(),
            [](const Dish& d) { return d.isStopped(); }));
    report.ingredientCount = static_cast<int>(cafe.menu().allIngredients().size());
    return report;
}