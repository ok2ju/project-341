# T01 Project setup

Status: todo
Depends on: none
Read: PLAN sections 1, 2, 3, 11, 13

## Do

folders, CMake presets `debug`, `release` and `timing`, pinned dependencies, module libraries, the generated name header from section 1, `core` logging, one sample test, a test program for each folder under `tests/acceptance/` whose test cases all carry the label `<ticket>`, the `slow` and `timing` labels set per test case, an empty `tests/support/` library, the build step that copies `assets/` next to the executable, the compile definition that gives tests the asset folder, `tools/check_includes.py`, `docs/BACKLOG.md` with the debug overlay for bot beliefs and goals as its first item, `docs/BUILDING.md` (prerequisites and the configure, build, test and run commands for macOS and Windows), `.gitattributes`, `.editorconfig`, `.clang-format`, `.clang-tidy`, the `format` and `format-check` targets, the `lint` preset. Extend `.gitignore` and `docs/DECISIONS.md`.

## Do not

overwrite a file that already exists.

## Test scenarios

none

## Acceptance checks

- [ ] [manual] a clean checkout configures, builds and passes tests using only the commands in `CLAUDE.md`.
  - Command: `git clone -q . "$TMPDIR/co"`, then the nine commands of the first block under "Commands" in `CLAUDE.md`, in that folder.
  - Pass: every command exits 0.
- [ ] [manual] Adding an SDL include to `src/sim` fails the build.
  - Command: add `#include <SDL3/SDL.h>` to a source file in `src/sim`; `cmake --build --preset debug`; `git checkout --` the file.
  - Pass: the build exits non-zero, and its output names the include.
- [ ] [manual] Adding a `render` include to `src/sim` fails `ctest`.
  - Command: add an include of a `render` header to a source file in `src/sim`; `cmake --build --preset debug`; `ctest --preset debug`; `git checkout --` the file.
  - Pass: `ctest` exits non-zero, and its output names the include.
- [ ] [manual] `#include <chrono>` in `src/sim` fails `ctest`.
  - Command: add `#include <chrono>` to a source file in `src/sim`; `cmake --build --preset debug`; `ctest --preset debug`; `git checkout --` the file.
  - Pass: `ctest` exits non-zero, and its output names the include.
- [ ] [manual] A badly formatted file fails `format-check`.
  - Command: break the formatting of a source file; `cmake --build --preset debug --target format-check`; `git checkout --` the file.
  - Pass: non-zero exit.
- [ ] [manual] A variable named `Bad_Name` fails the `lint` build.
  - Command: add `int Bad_Name = 0;` to a source file; `cmake --preset lint && cmake --build --preset lint`; `git checkout --` the file.
  - Pass: non-zero exit, and the output names `Bad_Name`.
- [ ] [manual] Changing the display name in CMake changes it everywhere after a rebuild.
  - Command: configure with another display name, build, then run `strings` on the binary.
  - Pass: the new name is present and the old name is absent.
- [ ] [manual] A test program under `tests/acceptance/` that does not compile fails `ctest`, and every other test still builds and passes.
  - Command: add a folder under `tests/acceptance/` whose test has a missing include; `cmake --build --preset debug`; `ctest --preset debug`; remove the folder.
  - Pass: exactly one test fails.
- [ ] [manual] A test case labelled `slow` runs in `release` and not in `debug`; one labelled `timing` runs only in the `timing` preset.
  - Command: `ctest --preset debug -N`, `ctest --preset release -N` and `ctest --preset timing -N`.
  - Pass: the `slow` case is listed in `release` only, and the `timing` case in `timing` only.

## Results

_commands run, output summary, commit_
