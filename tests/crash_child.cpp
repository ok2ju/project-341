// The child program of the crash log tests (decision 652): crash_child <log file> <mode>.
// It opens the log, installs the crash handler and crashes in the way that <mode> names.
// tests/crash_test.cmake runs it and reads the log. In the mode `fault` it first prints
// "fault 0x<address of faultHere>" to stdout. In the mode `pipe` stderr is a pipe that nobody
// reads when it crashes.

#include "core/crash.h"
#include "core/log.h"

#include <csignal>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <string_view>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <array>
#include <unistd.h>
#endif

namespace {

#ifdef _MSC_VER
#define P341_NOINLINE __declspec(noinline)
#else
#define P341_NOINLINE [[gnu::noinline]]
#endif

// A real memory fault inside a function that has an address of its own. The address 1 is in no
// mapped page. It is not the null pointer, because the sanitizer of the debug build ends the
// program at a null write before the processor faults.
P341_NOINLINE void faultHere() {
    volatile std::uintptr_t unmapped = 1;
    *reinterpret_cast<volatile char *>(unmapped) = 1;
}

} // namespace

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
    if (mode == "fault") {
        std::printf("fault 0x%llx\n",
                    static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(&faultHere)));
        std::fflush(stdout);
        faultHere();
    }
    if (mode == "terminate") {
        std::terminate();
    }
#ifndef _WIN32
    if (mode == "pipe") {
        std::array<int, 2> ends{};
        if (pipe(ends.data()) != 0 || dup2(ends[1], STDERR_FILENO) < 0) {
            return 2;
        }
        close(ends[0]); // from here on a write to stderr raises SIGPIPE
        close(ends[1]);
        faultHere();
    }
    if (mode == "trap") {
        __builtin_trap(); // the trap of a compiler check: SIGTRAP on arm64
    }
#endif
#ifdef _WIN32
    if (mode == "exception") {
        // An exception code of this program, so that no debugger or sanitizer takes it.
        constexpr DWORD kTestException = 0xE0000341;
        RaiseException(kTestException, EXCEPTION_NONCONTINUABLE, 0, nullptr);
    }
#endif
    return 2; // an unknown mode, or the handler came back
}
