#pragma once
#include <filesystem>
#include <string>

class Logger {
public:
    static void setFile(const std::filesystem::path& path);
    static bool write(const std::string& message);

private:
    static std::filesystem::path& file();
};