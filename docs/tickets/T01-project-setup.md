# T01 Project setup

Status: done
Depends on: none
Read: PLAN sections 1, 2, 3, 11, 13

## Do

folders, CMake presets `debug`, `release` and `timing`, pinned dependencies, module libraries, the generated name header from section 1, `core` logging, one sample test, a test program for each folder under `tests/acceptance/` whose test cases all carry the label `<ticket>`, the `slow` and `timing` labels set per test case, an empty `tests/support/` library, the build step that copies `assets/` next to the executable, the compile definition that gives tests the asset folder, `tools/check_includes.py`, `docs/BACKLOG.md` with the debug overlay for bot beliefs and goals as its first item, `docs/BUILDING.md` (prerequisites and the configure, build, test and run commands for macOS and Windows), `.gitattributes`, `.editorconfig`, `.clang-format`, `.clang-tidy`, the `format` and `format-check` targets, the `lint` preset. Extend `.gitignore` and `docs/DECISIONS.md`.

## Do not

overwrite a file that already exists.

## Test scenarios

none

## Acceptance checks

In the commands below, `SIM` is `src/sim/placeholder.cpp` and `LOG` is `src/core/log.cpp`. "Inject LINE into FILE" is `cp FILE "$TMPDIR/p341.bak"; printf '%s\n' 'LINE' >> FILE`, and "restore FILE" is `cp "$TMPDIR/p341.bak" FILE`. The new files are untracked until the owner's commit, so the checks copy the working tree and restore from a copy (decision 159).

- [x] [manual] a clean checkout configures, builds and passes tests using only the commands in `CLAUDE.md`.
  - Command: `rm -rf "$TMPDIR/co" && git clone -q . "$TMPDIR/co" && git ls-files -co --exclude-standard -z | rsync -a --from0 --files-from=- ./ "$TMPDIR/co/"`, then the nine commands of the first block under "Commands" in `CLAUDE.md`, in that folder.
  - Pass: every command exits 0, and the two build commands print no line with `warning:`.
- [x] [manual] Adding an SDL include to `src/sim` fails the build.
  - Command: inject `#include <SDL3/SDL.h>` into `SIM`; `cmake --build --preset debug`; restore `SIM`.
  - Pass: the build exits non-zero, and its output holds `SDL3/SDL.h`.
- [x] [manual] Adding a `render` include to `src/sim` fails `ctest`.
  - Command: inject `#include "render/placeholder.h"` into `SIM`; `cmake --build --preset debug`; `ctest --preset debug`; restore `SIM`.
  - Pass: `ctest` exits non-zero, only `check_includes` fails, and its output holds `render/placeholder.h`.
- [x] [manual] `#include <chrono>` in `src/sim` fails `ctest`.
  - Command: inject `#include <chrono>` into `SIM`; `cmake --build --preset debug`; `ctest --preset debug`; restore `SIM`.
  - Pass: `ctest` exits non-zero, and its output holds `<chrono>`.
- [x] [manual] A badly formatted file fails `format-check`.
  - Command: inject `int   badFormat( ){return 0;}` into `LOG`; `cmake --build --preset debug --target format-check`; restore `LOG`.
  - Pass: non-zero exit.
- [x] [manual] A variable named `Bad_Name` fails the `lint` build.
  - Command: inject `int Bad_Name = 0;` into `LOG`; `cmake --preset lint && cmake --build --preset lint`; restore `LOG`.
  - Pass: non-zero exit, and the output holds `Bad_Name`.
- [x] [manual] Changing the display name in CMake changes it everywhere after a rebuild.
  - Command: `cmake --preset debug -DP341_DISPLAY_NAME="Other Name" && cmake --build --preset debug && strings build/debug/project341 | grep -c "Other Name"; strings build/debug/project341 | grep -c "Project 341"`; then `cmake --preset debug -UP341_DISPLAY_NAME && cmake --build --preset debug`. Then the edit of the definition: `cp CMakeLists.txt "$TMPDIR/p341.bak"; sed -i '' 's/set(P341_DISPLAY_NAME "Project 341")/set(P341_DISPLAY_NAME "Edited Name")/' CMakeLists.txt; cmake --build --preset debug; strings build/debug/project341 | grep -c "Edited Name"; strings build/debug/project341 | grep -c "Project 341"; cp "$TMPDIR/p341.bak" CMakeLists.txt; cmake --build --preset debug`.
  - Pass: in both parts the count of the new name is 1 or more, and the count of `Project 341` is 0.
- [x] [manual] A test program under `tests/acceptance/` that does not compile fails `ctest`, and every other test still builds and passes.
  - Command: `mkdir tests/acceptance/T99-red && printf '#include <doctest/doctest.h>\n#include "core/missing.h"\nTEST_CASE("red") {}\n' > tests/acceptance/T99-red/red_test.cpp`; `cmake --build --preset debug`; `ctest --preset debug`; `ctest --preset debug -L T99-red`; `rm -r tests/acceptance/T99-red`.
  - Pass: the first `ctest` reports exactly one failed test, `T99-red.build`, and the second `ctest` exits non-zero.
- [x] [manual] A test case labelled `slow` runs in `release` and not in `debug`; one labelled `timing` runs only in the `timing` preset.
  - Command: `cmake --preset release && cmake --build --preset release && cmake --preset timing && cmake --build --preset timing`; `ctest --preset debug -N`; `ctest --preset release -N`; `ctest --preset timing -N`; `ctest --preset timing`.
  - Pass: `p341_tests/sample: a slow case` is listed in `release` only, `p341_tests/sample: a timing case` is listed in `timing` only, and the last command exits 0.

## Results

Run on the development Mac on 2026-12-25: Apple Clang 21.0.0, CMake 4.5.2, Ninja 1.13.2, LLVM 23.1.8. **Windows not verified**: there is no CI until T41, and T03 is the first ticket that builds on Windows. The MSVC branch of the CMake files (`/W4 /WX`, `/fsanitize=address`) has not been run.

Every result below is from the run after the fixes of review round 2.

The checks above:

1. Clean checkout: the checkout in `$TMPDIR/co` fetched its own dependencies. All nine commands gave exit 0, and no command printed a `warning:` line. `ctest --preset debug`: `100% tests passed out of 5`. `ctest --preset release`: `100% tests passed out of 6`.
2. SDL include in `src/sim`: build exit 1, `src/sim/placeholder.cpp:12:10: fatal error: 'SDL3/SDL.h' file not found`.
3. `render` include in `src/sim`: `ctest` exit 8, `80% tests passed, 1 tests failed out of 5`, `1 - check_includes (Failed)`, `src/sim/placeholder.cpp:12: #include "render/placeholder.h" [sim may not use render]`.
4. `<chrono>` in `src/sim`: `ctest` exit 8, `src/sim/placeholder.cpp:12: #include <chrono> [sim may not include <chrono>]`.
5. Bad format: `format-check` exit 1, `src/core/log.cpp:44:4: error: code should be clang-formatted [-Wclang-format-violations]`.
6. `Bad_Name`: lint exit 1, `src/core/log.cpp:44:5: error: invalid case style for variable 'Bad_Name' [readability-identifier-naming,-warnings-as-errors]`.
7. Display name: with `-D`, `Other Name` count 1 and `Project 341` count 0; after `-U`, `Project 341` count 1. After the edit of the line, `Edited Name` count 1 and `Project 341` count 0.
8. Red test program: build exit 1, `ctest` exit 8, `83% tests passed, 1 tests failed out of 6`, `8 - T99-red.build (Failed)`; `ctest --preset debug -L T99-red` exit 8.
9. Labels: `debug` lists neither case (5 tests), `release` lists the slow case only (6 tests), `timing` lists the timing case and `p341_tests.build` (2 tests); `ctest --preset timing` exit 0, `100% tests passed out of 2`.

`.scratch/T01-project-setup/plan.md` adds criteria 10 to 27 from the Read sections, the ADR and the decisions. All of them passed:

- 10: a test program that built once and then breaks: `86% tests passed, 1 tests failed out of 7`, `9 - T99-stale.build (Failed)`; its old case still passed.
- 11: `ctest --preset debug -L T99-probe` ran 2 tests and `ctest --preset release -L T99-probe` ran 3; all passed.
- 12: `python3 tools/check_includes.py src` with 15 injected lines that must fail (exit 1 with file, line number and text) and 4 cases that must pass (exit 0).
- 13: `<imgui.h>` in `bots`, `<miniaudio.h>` in `map`, `<glad/gl.h>` in `core` and in `ui`, `<SDL3/SDL.h>` in `render`: each build exit 1 with `file not found`.
- 14: `int p341Narrow(double value) { return value; }` in `LOG`: build exit 1, `[-Werror,-Wfloat-conversion]`.
- 15: `-fsanitize=address,undefined` is in 10 compile commands of `build/debug` and in none of `build/release`.
- 16: `grep -rnE 'Project 341|project341|project-341' src tests tools` printed nothing; `./build/debug/project341` printed `[info] Project 341` and exited 0.
- 17: `otool -L build/release/project341` lists 22 libraries, all under `/usr/lib/` or `/System/Library/`.
- 18: `diff -r assets build/debug/assets` printed nothing after a build.
- 19 and 20: every pin, the glad command and the 6 switched-off clang-tidy checks are in `docs/DECISIONS.md`.
- 21: the lint build names `bad_type`, `bad_value`, `Bad_Func`, `Bad_Param`, `badConstant`, `Bad_Ns` and `bad_macro`.
- 22 to 26: the style files hold the PLAN values, both tools come from `llvm@23`, `build/debug/src/` holds the 8 module libraries, the backlog starts with the overlay, and `docs/BUILDING.md` holds every command of `CLAUDE.md`.
- 27: `git diff --numstat HEAD` shows only added lines: `3 0 .gitignore`, `38 0 docs/DECISIONS.md`.

The full suite ran once before these: build and `ctest` in `debug` (5 tests), `release` (6) and `timing` (2), `format-check` and the lint build, each with exit 0 and no `warning:` line.

Review round 1 (`.scratch/T01-project-setup/review.md`) gave 9 findings. The owner's answer was to fix all of them. Each fix and its check:

- The display name was a cache entry, so an edit of its line did not reach a configured tree. It is a plain variable now (decision 175); check 7 covers the edit.
- `<program>.build` did not run in the `timing` preset. It carries the label `build` and the preset selects it (decision 174). With a stale program and with a program that never built, `ctest --preset timing -L <ticket>` gave exit 8 and the one failed test `<ticket>.build`.
- A test case name with `;` gave ctest tests that ran no case and passed. The build of the program now fails: `The test case name "stops at the wall; keeps speed" holds ';', ',', '*', '[', ']' or '\'.`
- The cases of a program run after its `.build` test. After an edit without a build, `ctest --preset debug -L T99-order` started `T99-order.build` first and then failed the edited case (exit 8).
- `tools/check_includes.py` had no committed test. `check_includes_self_test` runs 29 lines; with a wrong `MAY_USE` row or a wrong `RESTORE_CALL` it exits 1.
- A test preset that selects no test fails: `ctest --preset debug -L nope` gave exit 8.
- `logOpenFile` opens a UTF-8 path through `std::filesystem::path`, and on MSVC `doctest_with_main` gets `/fsanitize=address`. Both are for Windows and are **not verified**.
- The `Command` line of the last check holds the commands.

Review round 2 gave 5 findings. The owner's answer was to fix all of them. Each fix and its check:

- A test case name with `[`, `]` or `\`, and an empty name, still gave a ctest test that ran no case and passed, or no test at all. `tests/add_test_cases.cmake` refuses these names too. With the failing cases `"a range [0 to 1)"` and `"b range (0 to 1]"` the build exits 1 and `ctest --preset debug` reports the one failed test `T99-names.build`. With `TEST_CASE("")` the build exits 1 with `has an empty name`.
- A case that was renamed since the last build ran 0 cases and passed. The test of each case now fails on the doctest line `test cases: 0`. After a rename without a build, `ctest --preset debug -L T99-rename` gave exit 8, `T99-rename/first name (Failed)` and `Error regular expression found in output`.
- `check_includes_self_test` checked only the function behind the rules. It now also checks every module pair against a second copy of the ADR 4 table, and it runs the script on a temporary tree, where it expects exit 1 and three findings. Nine changed copies of the script each gave exit 1 with `--self-test`: `return 0` at the end of `main`, no `.cpp` in the suffix filter, no `.h` in it, no suffix filter, no finding for a file outside a module, findings that are not printed, `ui` in the `sim` row, `render` in the `audio` row, and a wrong `RESTORE_CALL`.
- The sample test of the log file uses a file name that is not ASCII, so on Windows it fails when `logOpenFile` reads the path in the ANSI code page. **Not verified**: it needs Windows. On macOS the test passes for both ways to open the file.
- The `timing` preset always selects `<program>.build`. For a program with no timing case, `ctest --preset timing -L T99-tnone` ran `T99-tnone.build` alone and gave exit 0. Decision 174 and `docs/BUILDING.md` now say that this exit 0 does not prove that a timing case ran.
- Decisions 168 and 174 name every ticket that they bind.

Notes on the run:

- It ran in a sandbox that denies writes to `.git/config` below the repository, so the trees `build/debug`, `build/release` and `build/lint` were configured once with `-DFETCHCONTENT_BASE_DIR="$TMPDIR/p341-T01/deps/<preset>"`. No project file holds that path. Check 1 ran without it. After `rm -rf build` the nine commands fetch into `build/<preset>/_deps`.
- The sandbox also denies the settings folder, so the program printed `[warn] the log file does not open: ...` before `[info] Project 341`. The log file on disk is not verified; the sample test covers writing a log file.
- Decisions 158 to 175 in `docs/DECISIONS.md` record the choices of this ticket. ADR 13 and the comment in `CLAUDE.md` still say that the `timing` preset runs the label `timing` only (decision 174).

Commit: one commit on the branch `T01-project-setup`, made on the owner's instruction after review round 2. The owner merges.
