# T01 Project setup

Status: todo
Depends on: none
Read: PLAN sections 1, 2, 3, 11, 13

## Do

folders, CMake presets `debug`, `release` and `timing`, pinned dependencies, module libraries, the generated name header from section 1, `core` logging, one sample test, a test program for each folder under `tests/acceptance/`, the `slow` and `timing` labels set per test case, an empty `tests/support/` library, `tools/check_includes.py`, `docs/BACKLOG.md`, `docs/BUILDING.md` (prerequisites and the configure, build, test and run commands for macOS and Windows), `.gitattributes`, `.editorconfig`, `.clang-format`, `.clang-tidy`, the `format` and `format-check` targets, the `lint` preset. Extend `.gitignore` and `docs/DECISIONS.md`.

## Do not

overwrite a file that already exists.

## Test scenarios

none

## Acceptance checks

- [ ] [manual] a clean checkout configures, builds and passes tests using only the commands in `CLAUDE.md`.
  - Command: _todo_
- [ ] [manual] Adding an SDL include to `src/sim` fails the build.
  - Command: _todo_
- [ ] [manual] Adding a `render` include to `src/sim` fails `ctest`.
  - Command: _todo_
- [ ] [manual] `#include <chrono>` in `src/sim` fails `ctest`.
  - Command: _todo_
- [ ] [manual] A badly formatted file fails `format-check`.
  - Command: _todo_
- [ ] [manual] A variable named `Bad_Name` fails the `lint` build.
  - Command: _todo_
- [ ] [manual] Changing the display name in CMake changes it everywhere after a rebuild.
  - Command: _todo_
- [ ] [manual] A test program under `tests/acceptance/` that does not compile fails `ctest`, and every other test still builds and passes.
  - Command: _todo_
- [ ] [manual] A test case labelled `slow` runs in `release` and not in `debug`; one labelled `timing` runs only in the `timing` preset.
  - Command: _todo_

## Results

_commands run, output summary, commit_
