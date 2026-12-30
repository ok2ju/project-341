#pragma once

#include <string>

namespace p341 {

// The exit code of the game after a crash (decision 652).
inline constexpr int kCrashExitCode = 3;

// From this call on, a fatal signal, an unhandled Windows exception or std::terminate writes one
// block to stderr, appends it to the file `logPath` and ends the program with kCrashExitCode:
//
//   [crash] <display name> <version>
//   [crash] os <system> <version> <architecture>
//   [crash] code <signal name, "exception 0x<code>" or "terminate">
//   [crash] base 0x<load address of the executable>
//   [crash] stack 0x<address> 0x<address> ...
//
// An address minus `base` is an offset into the executable, which the PDB or the dSYM of the
// build decodes (docs/BUILDING.md). `logPath` is UTF-8 and names a file that exists, the one of
// logOpenFile. With an empty path, or a file that does not open, the block goes to stderr only.
void installCrashHandler(const std::string &logPath);

} // namespace p341
