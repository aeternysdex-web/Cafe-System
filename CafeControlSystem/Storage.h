#pragma once
#include <filesystem>
#include <string>
#include "Cafe.h"

class DataStorage {
public:
    static void save(const Cafe& cafe, const std::filesystem::path& path);
    static void load(Cafe& cafe, const std::filesystem::path& path);
};

class ReportWriter {
public:
    static std::string buildText(const Cafe& cafe);
    static void saveReport(const Cafe& cafe, const std::filesystem::path& path);
    static void saveReceipt(const Order& order, const std::filesystem::path& path);
};