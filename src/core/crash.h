#pragma once

#include <string>

namespace p341 {

// The exit code of the game after a crash (decision 652).
inline constexpr int kCrashExitCode = 3;

// From this call on, a fatal signal, an unhandled Windows exception or std::terminate appends one
// block to the file `logPath`, writes it to stderr and ends the program with kCrashExitCode:
//
//   [crash] <display name> <version>
//   [crash] os <system> <version> <architecture>
//   [crash] code <signal name, "exception 0x<code>" or "terminate">
//   [crash] base 0x<load address of the executable>
//   [crash] stack 0x<address> 0x<address> ...
//
// The fatal signals are SIGSEGV, SIGILL, SIGFPE and SIGABRT, and on macOS also SIGBUS and SIGTRAP.
// The first address is the instruction that crashed, when the system gives it (a macOS signal, a
// Windows exception or processor fault). The next addresses are frames of the handler itself, and
// the callers follow them.
// An address minus `base` is an offset into the executable, which the PDB or the dSYM of the
// build decodes (docs/BUILDING.md). `logPath` is UTF-8 and names a file that exists, the one of
// logOpenFile. With an empty path, or a file that does not open, the block goes to stderr only.
void installCrashHandler(const std::string &logPath);

} // namespace p341
