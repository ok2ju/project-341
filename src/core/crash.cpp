#include "core/crash.h"

#include "core/names.h"

#include <algorithm>
#include <array>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <signal.h> // _pxcptinfoptrs
#include <windows.h>
#else
// The other system of this project is macOS (PLAN 1).
#include <execinfo.h>
#include <fcntl.h>
#include <mach-o/dyld.h>
#include <sys/sysctl.h>
#include <sys/ucontext.h>
#include <unistd.h>
#endif

namespace p341 {

namespace {

#if defined(__aarch64__) || defined(_M_ARM64)
constexpr std::string_view kArchitecture = "arm64";
#else
constexpr std::string_view kArchitecture = "x64";
#endif

constexpr std::size_t kMaxFrames = 64;
constexpr std::size_t kHeaderCapacity = 256; // the first two lines of the block
constexpr std::size_t kBlockCapacity = 2048; // the whole block: 65 addresses take 1235 characters
constexpr std::size_t kVersionCapacity = 64; // the version text of the system
constexpr std::size_t kHexDigits = 2 * sizeof(std::uintptr_t);
constexpr std::size_t kBitsPerHexDigit = 4;

#ifdef _WIN32
using FileHandle = HANDLE;
const FileHandle kNoFile = INVALID_HANDLE_VALUE;
#else
using FileHandle = int;
constexpr FileHandle kNoFile = -1;
#endif

// Text of a fixed size. A crash handler must not allocate: the heap can be the thing that broke.
// Text that does not fit is cut.
template <std::size_t Capacity> struct Text {
    std::array<char, Capacity> chars{};
    std::size_t size = 0;

    void append(std::string_view text) {
        const std::size_t count = std::min(text.size(), Capacity - size);
        std::copy_n(text.begin(), count, chars.begin() + static_cast<std::ptrdiff_t>(size));
        size += count;
    }

    // "0x" and every digit of the value, so each address has the same width.
    void appendHex(std::uintptr_t value) {
        constexpr std::string_view kDigits = "0123456789abcdef";
        std::array<char, kHexDigits> digits{};
        for (std::size_t index = 0; index < kHexDigits; ++index) {
            const std::size_t shift = kBitsPerHexDigit * (kHexDigits - 1 - index);
            digits[index] = kDigits[(value >> shift) & (kDigits.size() - 1)];
        }
        append("0x");
        append({digits.data(), digits.size()});
    }

    std::string_view view() const { return {chars.data(), size}; }
};

// What installCrashHandler prepares, so that the handler only formats and writes.
struct CrashState {
    Text<kHeaderCapacity> header; // the first two lines of the block
    std::uintptr_t base = 0;      // the load address of the executable
    FileHandle file = kNoFile;
};

CrashState &crashState() {
    static CrashState state;
    return state;
}

// "macOS 27.2" or "Windows 10.0.26100".
std::string systemName() {
#ifdef _WIN32
    // GetVersionEx reports Windows 8 to a program with no manifest. RtlGetVersion does not.
    using RtlGetVersionFunction = LONG(WINAPI *)(OSVERSIONINFOW *);
    OSVERSIONINFOW info{};
    info.dwOSVersionInfoSize = sizeof(info);
    const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    const FARPROC address = ntdll != nullptr ? GetProcAddress(ntdll, "RtlGetVersion") : nullptr;
    if (address == nullptr) {
        return "Windows";
    }
    // The documented way to reach a function that has no import library.
    reinterpret_cast<RtlGetVersionFunction>(address)(&info);
    return "Windows " + std::to_string(info.dwMajorVersion) + "." +
           std::to_string(info.dwMinorVersion) + "." + std::to_string(info.dwBuildNumber);
#else
    std::array<char, kVersionCapacity> version{};
    std::size_t size = version.size() - 1; // keeps the last 0
    if (sysctlbyname("kern.osproductversion", version.data(), &size, nullptr, 0) != 0) {
        return "macOS";
    }
    return std::string("macOS ") + version.data();
#endif
}

std::uintptr_t loadAddress() {
#ifdef _WIN32
    return reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
#else
    // Image 0 is the executable.
    return reinterpret_cast<std::uintptr_t>(_dyld_get_image_header(0));
#endif
}

// Opens the log file a second time, for appending. The handler cannot use the stream of log.cpp.
FileHandle openForAppend(const std::string &logPath) {
    if (logPath.empty()) {
        return kNoFile;
    }
#ifdef _WIN32
    // A narrow path would be read in the ANSI code page, so it goes through char8_t.
    const std::filesystem::path path(std::u8string(logPath.begin(), logPath.end()));
    return CreateFileW(path.c_str(), FILE_APPEND_DATA,
                       FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                       OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
#else
    return open(logPath.c_str(), O_WRONLY | O_APPEND | O_CLOEXEC);
#endif
}

void closeFile(FileHandle file) {
    if (file == kNoFile) {
        return;
    }
#ifdef _WIN32
    CloseHandle(file);
#else
    close(file);
#endif
}

// The result is not checked: the program ends next, and there is no other place to report to.
void writeTo(FileHandle file, std::string_view text) {
    if (file == kNoFile) {
        return;
    }
#ifdef _WIN32
    DWORD written = 0;
    WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
#else
    static_cast<void>(write(file, text.data(), text.size()));
#endif
}

FileHandle standardError() {
#ifdef _WIN32
    const HANDLE handle = GetStdHandle(STD_ERROR_HANDLE);
    return handle != nullptr ? handle : kNoFile;
#else
    return STDERR_FILENO;
#endif
}

std::size_t captureStack(std::array<void *, kMaxFrames> &frames) {
#ifdef _WIN32
    return CaptureStackBackTrace(0, static_cast<DWORD>(frames.size()), frames.data(), nullptr);
#else
    const int count = backtrace(frames.data(), static_cast<int>(frames.size()));
    return count > 0 ? static_cast<std::size_t>(count) : 0;
#endif
}

// Writes the block and ends the program. It runs inside a signal handler, so it calls the
// operating system only and never allocates.
// ponytail: a stack overflow leaves no stack for this function, so it writes no block. A signal
// stack (sigaltstack) is the way, when such a crash is ever reported.
// `address` is the instruction that crashed, or 0 when the system does not give it. It goes first
// in the stack line, before the stack walk: the walk starts in this handler, and on macOS it goes
// from the handler to the caller of that instruction and leaves the instruction itself out.
[[noreturn]] void crash(std::string_view code, std::uintptr_t address) {
    const CrashState &state = crashState();
    std::array<void *, kMaxFrames> frames{};
    const std::size_t frameCount = captureStack(frames);

    Text<kBlockCapacity> block;
    block.append(state.header.view());
    block.append("[crash] code ");
    block.append(code);
    block.append("\n[crash] base ");
    block.appendHex(state.base);
    block.append("\n[crash] stack");
    if (address != 0) {
        block.append(" ");
        block.appendHex(address);
    }
    for (std::size_t index = 0; index < frameCount; ++index) {
        block.append(" ");
        block.appendHex(reinterpret_cast<std::uintptr_t>(frames[index]));
    }
    block.append("\n");

    // The file first: a write to stderr can block, or fail when nothing reads it.
    writeTo(state.file, block.view());
#ifndef _WIN32
    // A closed pipe as stderr must not end the program before the exit code below.
    std::signal(SIGPIPE, SIG_IGN);
#endif
    writeTo(standardError(), block.view());
    std::_Exit(kCrashExitCode);
}

std::string_view signalName(int number) {
    switch (number) {
    case SIGSEGV:
        return "SIGSEGV";
    case SIGILL:
        return "SIGILL";
    case SIGFPE:
        return "SIGFPE";
    case SIGABRT:
        return "SIGABRT";
#ifndef _WIN32
    case SIGBUS:
        return "SIGBUS";
    case SIGTRAP:
        return "SIGTRAP";
#endif
    default:
        return "signal";
    }
}

#ifdef _WIN32
// The C runtime turns a processor fault on the main thread into a signal before the exception
// filter below can see it. For that call it keeps the exception in _pxcptinfoptrs. std::raise
// and abort leave the pointer null.
void onSignal(int number) {
    const auto *exception = static_cast<const EXCEPTION_POINTERS *>(_pxcptinfoptrs);
    crash(signalName(number),
          exception != nullptr
              ? reinterpret_cast<std::uintptr_t>(exception->ExceptionRecord->ExceptionAddress)
              : 0);
}
#else
// The instruction that the signal interrupted.
std::uintptr_t interruptedAddress(void *context) {
#ifdef __aarch64__
    const auto *machine = static_cast<const ucontext_t *>(context)->uc_mcontext;
    return static_cast<std::uintptr_t>(__darwin_arm_thread_state64_get_pc(machine->__ss));
#else
    // Only arm64 is built for macOS (decision 654), so no other register layout is read here.
    static_cast<void>(context);
    return 0;
#endif
}

void onSignal(int number, siginfo_t * /*info*/, void *context) {
    crash(signalName(number), interruptedAddress(context));
}
#endif

void onTerminate() { crash("terminate", 0); }

#ifdef _WIN32
LONG WINAPI onException(EXCEPTION_POINTERS *exception) {
    constexpr std::size_t kCodeCapacity = 64; // "exception " and one number
    Text<kCodeCapacity> code;
    code.append("exception ");
    code.appendHex(exception->ExceptionRecord->ExceptionCode);
    crash(code.view(),
          reinterpret_cast<std::uintptr_t>(exception->ExceptionRecord->ExceptionAddress));
}
#endif

} // namespace

void installCrashHandler(const std::string &logPath) {
    CrashState &state = crashState();
    state.header = {};
    state.header.append("[crash] ");
    state.header.append(kDisplayNameAndVersion);
    state.header.append("\n[crash] os ");
    state.header.append(systemName());
    state.header.append(" ");
    state.header.append(kArchitecture);
    state.header.append("\n");
    state.base = loadAddress();
    closeFile(state.file);
    state.file = openForAppend(logPath);

    // The first call of backtrace loads its library, which allocates. It must not happen first
    // inside the handler.
    std::array<void *, kMaxFrames> frames{};
    captureStack(frames);

#ifdef _WIN32
    for (const int number : {SIGSEGV, SIGILL, SIGFPE, SIGABRT}) {
        std::signal(number, onSignal);
    }
    SetUnhandledExceptionFilter(onException);
#else
    // sigaction, not std::signal: only its handler gets the address of the crash. SIGTRAP is what
    // a trap of the compiler or of a system library raises on arm64.
    struct sigaction action{};
    action.sa_sigaction = onSignal;
    action.sa_flags = SA_SIGINFO;
    sigemptyset(&action.sa_mask);
    for (const int number : {SIGSEGV, SIGBUS, SIGILL, SIGTRAP, SIGFPE, SIGABRT}) {
        sigaction(number, &action, nullptr);
    }
#endif
    std::set_terminate(onTerminate);
}

} // namespace p341
