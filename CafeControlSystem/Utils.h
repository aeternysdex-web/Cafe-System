#pragma once
#include <cstdio>
#include <string>
#include "Exceptions.h"

inline std::string formatMoney(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.2f", value);
    return buffer;
}

inline std::string trim(const std::string& text) {
    std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    std::size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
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