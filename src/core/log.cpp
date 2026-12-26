#include "core/log.h"

#include <filesystem>
#include <fstream>
#include <iostream>

namespace p341 {

namespace {

std::ofstream &logFile() {
    static std::ofstream file;
    return file;
}

void writeLine(std::string_view level, std::string_view message) {
    std::cerr << '[' << level << "] " << message << '\n';
    std::ofstream &file = logFile();
    if (file.is_open()) {
        // Flush each line, so the file is complete after a crash.
        file << '[' << level << "] " << message << '\n' << std::flush;
    }
}

} // namespace

bool logOpenFile(const std::string &path) {
    std::ofstream &file = logFile();
    file.close();
    file.clear();
    // A narrow path would be read in the ANSI code page on Windows, so it goes through char8_t.
    const std::filesystem::path utf8Path(std::u8string(path.begin(), path.end()));
    file.open(utf8Path, std::ios::out | std::ios::trunc);
    return file.is_open();
}

void logInfo(std::string_view message) { writeLine("info", message); }

void logWarn(std::string_view message) { writeLine("warn", message); }

void logError(std::string_view message) { writeLine("error", message); }

} // namespace p341
