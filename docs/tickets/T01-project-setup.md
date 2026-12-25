# T01 Project setup

Status: todo
Depends on: none
Read: PLAN sections 1, 2, 3, 11

## Do

folders, CMake presets `debug` and `release`, pinned dependencies, module libraries, the generated name header from section 1, one sample test, a test program for each folder under `tests/acceptance/`, `tools/check_includes.py`, `docs/DECISIONS.md`, `docs/BACKLOG.md`, `docs/BUILDING.md` (prerequisites and the configure, build, test and run commands for macOS and Windows), `.gitignore`, `.gitattributes`, `.editorconfig`, `.clang-format`, `.clang-tidy`, the `format` and `format-check` targets, the `lint` preset.

PLAN lines outside section 12 that name T01, copied word for word:

- Section 2: Dependencies MUST come from CMake `FetchContent`, pinned to an exact release tag or commit. T01 picks the newest stable release of each and records it in `docs/DECISIONS.md`. Nothing newer than OpenGL 4.1 is allowed, because macOS stops there.
- Section 2: glad is the one exception to `FetchContent`: its generated files are committed, and T01 records the generator settings.
- Section 2: clang-format and clang-tidy are tools, not dependencies. Both come from one LLVM major version, installed with Homebrew as `llvm@N`. T01 picks N and records it, and CI installs the same N, so the Mac and CI run the same tools.
- Section 11: From T02 on, each ticket's acceptance tests are written before its code (`CLAUDE.md` gives the steps). They live in `tests/acceptance/<ticket>/`, where `<ticket>` is the ticket's file name without `.md`. Each folder builds its own test program, so a test for code that does not exist yet breaks only that program. T01 and T20 have no acceptance tests: T01 creates the test runner, and T20's checks are CI results.
- Section 11: clang-tidy check groups: `clang-analyzer-*`, `bugprone-*`, `performance-*`, `modernize-*`, `readability-*`, `cppcoreguidelines-init-variables` and `cppcoreguidelines-pro-type-member-init`. T01 may switch off single checks that fight this plan, and MUST record each one with a reason in `docs/DECISIONS.md`. Only headers under `src/` are checked.

## Do not

_None listed in PLAN section 12._

## Files expected to change

_None listed in PLAN section 12._

## Test scenarios

none

## Acceptance checks

- [ ] a clean checkout configures, builds and passes tests using only the commands in `CLAUDE.md`
  - Command: _todo_
- [ ] Adding an SDL include to `src/sim` fails the build
  - Command: _todo_
- [ ] Adding a `render` include to `src/sim` fails `ctest`
  - Command: _todo_
- [ ] A badly formatted file fails `format-check`
  - Command: _todo_
- [ ] A variable named `Bad_Name` fails the `lint` build
  - Command: _todo_
- [ ] `#include <chrono>` in `src/sim` fails `ctest`
  - Command: _todo_
- [ ] Changing the display name in CMake changes it everywhere after a rebuild
  - Command: _todo_
- [ ] With the commands in `CLAUDE.md`, a test program under `tests/acceptance/` that does not compile fails `ctest`, and every other test still builds and passes
  - Command: _todo_

OWNER: build and run the tests on the Windows PC with `docs/BUILDING.md`, and report the result.

## Results

_commands run, output summary, commit_
