#pragma once

#include <string>
#include <string_view>

namespace p341 {

// Every log line goes to stderr as "[info] text", "[warn] text" or "[error] text". A line holds no
// timestamp, because only `app` reads the clock (ADR 12).

// Also writes every later line to this file. `path` is UTF-8, as SDL returns it. The file starts
// empty. Returns false when the file does not open; the lines then go to stderr only.
bool logOpenFile(const std::string &path);

// logOpenFile that keeps the file of the run before: it first renames `path` to `previousPath`.
// A missing file `path` is no error. When the rename fails for any other reason, the old lines
// stay in `path`, the new lines follow them, and a warning line gives the reason.
bool logOpenFileKeepPrevious(const std::string &path, const std::string &previousPath);

void logInfo(std::string_view message);
void logWarn(std::string_view message);
void logError(std::string_view message);

} // namespace p341
