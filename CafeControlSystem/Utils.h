#pragma once
#include <array>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <stdexcept>
#include <string>
#include <vector>
#include "Exceptions.h"

inline std::string formatMoney(double value) {
    std::array<char, 32> buffer{};
    std::snprintf(buffer.data(), buffer.size(), "%.2f", value);
    return buffer.data();
}

inline std::vector<std::string> split(const std::string& text, char separator) {
    std::vector<std::string> parts;
    std::string current;
    for (char c : text) {
        if (c == separator) {
            parts.push_back(current);
            current.clear();
        }
        else {
            current += c;
        }
    }
    parts.push_back(current);
    return parts;
}

inline std::string trim(const std::string& text) {
    std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    std::size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}

inline std::string nowString() {
    std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    std::array<char, 32> buffer{};
    std::strftime(buffer.data(), buffer.size(), "%d.%m.%Y %H:%M", &local);
    return buffer.data();
}

inline bool hasBadChars(const std::string& text) {
    return text.find_first_of("|;\n\r") != std::string::npos;
}

inline void checkText(const std::string& value, const std::string& field) {
    if (trim(value).empty())
        throw ValidationError(field + " не может быть пустым");
    if (hasBadChars(value))
        throw ValidationError(field + " содержит запрещённые символы ( | ; )");
}

inline double parseDouble(const std::string& text, const std::string& field) {
    try {
        std::size_t used = 0;
        double value = std::stod(text, &used);
        if (used != text.size()) throw std::invalid_argument("tail");
        return value;
    }
    catch (const std::exception&) {
        throw ValidationError(field + ": «" + text + "» - это не число");
    }
}

inline int parseInt(const std::string& text, const std::string& field) {
    try {
        std::size_t used = 0;
        int value = std::stoi(text, &used);
        if (used != text.size()) throw std::invalid_argument("tail");
        return value;
    }
    catch (const std::exception&) {
        throw ValidationError(field + ": «" + text + "» - это не целое число");
    }
}