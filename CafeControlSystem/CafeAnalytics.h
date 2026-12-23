#pragma once
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Combo.h"
#include "Person.h"

class Cafe;

struct EmployeeStat {
    std::string name;
    int receipts = 0;
    double revenue = 0.0;
};

struct ShiftReport {
    double revenue = 0.0;
    int receiptCount = 0;
    double discountSum = 0.0;
    double averageCheck = 0.0;
    double maxCheck = 0.0;
    double minCheck = 0.0;
    std::vector<EmployeeStat> employees;
    std::vector<std::pair<std::string, int>> topDishes;
    std::map<int, int> customersByDiscount;
    int openOrders = 0;
    int stoppedDishes = 0;
    int ingredientCount = 0;
};

class CafeAnalytics {
public:
    static SalesAnalysis analyzeSales(const Cafe& cafe, int minReceipts = 2);
    static ShiftReport makeReport(const Cafe& cafe);
    static std::vector<const Person*> allPeople(const Cafe& cafe);
};