// The child program of the crash log tests (decision 652): crash_child <log file> <mode>.
// It opens the log, installs the crash handler and crashes in the way that <mode> names.
// tests/crash_test.cmake runs it and reads the log.

#include "core/crash.h"
#include "core/log.h"

#include <csignal>
#include <exception>
#include <string_view>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

int main(int argc, char **argv) {
    if (argc != 3) {
        return 2;
    }
    const std::string_view mode = argv[2];
    p341::logOpenFile(argv[1]);
    p341::logInfo("before the crash");
    p341::installCrashHandler(argv[1]);

    if (mode == "signal") {
        std::raise(SIGSEGV);
    }
    if (mode == "terminate") {
        std::terminate();
    }
#ifdef _WIN32
    if (mode == "exception") {
        // An exception code of this program, so that no debugger or sanitizer takes it.
        constexpr DWORD kTestException = 0xE0000341;
        RaiseException(kTestException, EXCEPTION_NONCONTINUABLE, 0, nullptr);
    }
#endif
    return 2; // an unknown mode, or the handler came back
}
