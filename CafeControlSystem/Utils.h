#pragma once
#include <cstdio>
#include <string>

//Переводит число в денежную строку с двумя знаками после запятой
inline std::string formatMoney(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.2f", value);
    return buffer;
}

//Убирает случайные пробелы и переносы строк по краям текста
inline std::string trim(const std::string& text) {
    std::size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return ""; //строка состояла только из пробелов
    std::size_t last = text.find_last_not_of(" \t\r\n");
    return text.substr(first, last - first + 1);
}