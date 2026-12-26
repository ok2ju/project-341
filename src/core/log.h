#pragma once

#include <string>
#include <string_view>

namespace p341 {

// Every log line goes to stderr as "[info] text", "[warn] text" or "[error] text". A line holds no
// timestamp, because only `app` reads the clock (ADR 12).

// Also writes every later line to this file. `path` is UTF-8, as SDL returns it. The file starts
// empty. Returns false when the file does not open; the lines then go to stderr only.
bool logOpenFile(const std::string &path);

void logInfo(std::string_view message);
void logWarn(std::string_view message);
void logError(std::string_view message);

} // namespace p341
