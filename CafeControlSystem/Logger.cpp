#include "Logger.h"
#include <fstream>
#include "Utils.h"

std::filesystem::path& Logger::file() {
    static std::filesystem::path path = "cafe.log";
    return path;
}

void Logger::setFile(const std::filesystem::path& path) {
    file() = path;
}

bool Logger::write(const std::string& message) {
    std::ofstream out(file(), std::ios::app);
    if (!out.is_open()) return false;
    out << "[" << nowString() << "] " << message << "\n";
    return static_cast<bool>(out);
}