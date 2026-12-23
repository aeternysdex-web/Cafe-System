#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "Cafe.h"

class DataStorage {
public:
    static void save(const Cafe& cafe, const std::filesystem::path& path);
    static void load(Cafe& cafe, const std::filesystem::path& path);

private:
    static bool loadEntityRecord(Cafe& loaded, const std::vector<std::string>& parts, bool& adminSeen);
    static void loadStaff(Cafe& loaded, const std::vector<std::string>& parts, bool& adminSeen);
    static void loadCustomer(Cafe& loaded, const std::vector<std::string>& parts);
    static void loadCategory(Cafe& loaded, const std::vector<std::string>& parts);
    static void loadDish(Cafe& loaded, const std::vector<std::string>& parts);
    static void loadCombo(Cafe& loaded, const std::vector<std::string>& parts);
    static void loadTable(Cafe& loaded, const std::vector<std::string>& parts);
    static void storeOrder(Cafe& loaded, const Order& order);
    static void finalizeLoaded(Cafe& loaded, int maxNumber);
};

class ReportWriter {
public:
    static std::string buildText(const Cafe& cafe);
    static void saveReport(const Cafe& cafe, const std::filesystem::path& path);
    static void saveReceipt(const Order& order, const std::filesystem::path& path);
};