#include "core/log.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <system_error>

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

// A narrow path would be read in the ANSI code page on Windows, so it goes through char8_t.
std::filesystem::path utf8Path(const std::string &path) {
    return {std::u8string(path.begin(), path.end())};
}

// `mode` is std::ios::trunc for an empty file or std::ios::app to keep the lines of the file.
bool openStream(const std::string &path, std::ios::openmode mode) {
    std::ofstream &file = logFile();
    file.close();
    file.clear();
    file.open(utf8Path(path), std::ios::out | mode);
    return file.is_open();
}

} // namespace

bool logOpenFile(const std::string &path) { return openStream(path, std::ios::trunc); }

bool logOpenFileKeepPrevious(const std::string &path, const std::string &previousPath) {
    // Windows does not rename a file that this program holds open.
    logFile().close();
    std::error_code renameError;
    std::filesystem::rename(utf8Path(path), utf8Path(previousPath), renameError);
    const bool oldLinesInPlace = renameError && renameError != std::errc::no_such_file_or_directory;
    if (!openStream(path, oldLinesInPlace ? std::ios::app : std::ios::trunc)) {
        return false;
    }
    if (oldLinesInPlace) {
        logWarn("the log of the run before was not renamed, so it stays above this line: " +
                renameError.message());
    }
    return true;
}

void logInfo(std::string_view message) { writeLine("info", message); }

void logWarn(std::string_view message) { writeLine("warn", message); }

void logError(std::string_view message) { writeLine("error", message); }

} // namespace p341
