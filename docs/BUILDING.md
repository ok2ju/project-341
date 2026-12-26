# Building

The game is C++20, built with CMake presets and Ninja. CMake downloads the dependencies with `git` the first time a build tree is configured, so that step needs a network connection. `docs/DECISIONS.md` lists the pinned versions.

Run every command from the repository root.

## Prerequisites

### macOS (Apple Silicon)

- Xcode Command Line Tools, for Apple Clang, `git` and Python 3: `xcode-select --install`
- Homebrew packages: `brew install cmake ninja llvm@23`
  - CMake 3.26 or newer, and Ninja.
  - `llvm@23` gives `clang-format` and `clang-tidy`. Only the `format`, `format-check` and `lint` commands need it. The build looks for both tools in `/opt/homebrew/opt/llvm@23/bin` and nowhere else, so every machine uses the same LLVM major version.

### Windows 10/11 (x64)

- Visual Studio 2022, or its Build Tools, with the workload "Desktop development with C++". It brings MSVC, CMake and Ninja. Add the component "C++ AddressSanitizer": the `debug` preset uses it.
- Git for Windows and Python 3, both on `PATH`.
- Run every command from the "x64 Native Tools Command Prompt for VS 2022", so that `cl`, `cmake` and `ninja` are found.

The Windows steps have not been run yet. T03 is the first ticket that builds on Windows.

## Configure, build and test

The same commands work on macOS and Windows.

```
cmake --preset debug        # configure; AddressSanitizer on, and UBSan on macOS
cmake --build --preset debug
ctest --preset debug        # every test except the labels slow and timing

cmake --preset release
cmake --build --preset release
ctest --preset release      # every test except the label timing
```

The tests of one ticket:

```
ctest --preset debug -L <ticket>
ctest --preset release -L <ticket>   # also, for a ticket with slow cases
```

- A build tree is `build/<preset>`.
- A build does not stop at the first error. When a test program does not compile, the other programs still build, and `ctest` reports the one failing test `<program>.build`.
- `ctest` fails when a filter such as `-L <ticket>` selects no test. The `timing` preset always selects `<program>.build`, so there exit 0 does not prove that a timing case ran: read the output of the case.
- A test case name is not empty and holds no `;`, `,`, `*`, `[`, `]` or `\`. The build of the test program fails on such a name.
- `tools/check_includes.py` runs as the tests `check_includes` and `check_includes_self_test`.

## Run

### macOS

```
./build/debug/project341
./build/release/project341
```

The log file is `~/Library/Application Support/project-341/project-341/project341.log`.

### Windows

```
build\debug\project341.exe
build\release\project341.exe
```

The log file is `%APPDATA%\project-341\project-341\project341.log`.

On both systems the build copies `assets/` next to the executable, into `build/<preset>/assets`.

## Format, lint and timing (macOS only)

```
cmake --build --preset debug --target format         # rewrite files with clang-format
cmake --build --preset debug --target format-check   # fail on any formatting difference
cmake --preset lint && cmake --build --preset lint   # clang-tidy, every warning is an error
```

The timing checks run in release on the development Mac. The `timing` preset uses the tree `build/release`.

```
cmake --preset timing
cmake --build --preset timing
ctest --preset timing                # the timing tests, and the build check of each test program
```
