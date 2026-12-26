# T03 Gate: foundation

Status: needs-owner-check
Depends on: T01, T02
Read: PLAN sections 2, 4, 11

## Do

### Checklist

- the window opens on both systems
- the mouse is captured and released
- fullscreen toggles

### Values to try

none

### Final values

## Test scenarios

none

## Acceptance checks

- [x] [manual] debug and release build with zero warnings and pass all tests; `format-check` and the `lint` build are clean.
  - Command: the nine commands of the first block under "Commands" in `CLAUDE.md`.
  - Pass: all exit 0, and no output line is a warning.
- [ ] [owner] OWNER CHECK: the project builds and passes its tests on the Windows PC, and the checklist holds on macOS and Windows.

OWNER: Windows. Read the prerequisites in `docs/BUILDING.md`. Check out commit `dc4eaba` (the code equals `main`). In the "x64 Native Tools Command Prompt for VS 2022" run: `cmake --preset debug`, `cmake --build --preset debug`, `ctest --preset debug`, `cmake --preset release`, `cmake --build --preset release`, `ctest --preset release`, then `build\release\project341.exe`. Pass: each command exits 0, no output line is a warning, and each `ctest` prints `100% tests passed`.

OWNER: macOS. In Terminal run `./build/release/project341`.

OWNER: The checklist, on each system. (1) The window opens, 1280 x 720. (2) With the window in focus the pointer is hidden and stays inside. F1 opens the overlay and frees the pointer. F1 again captures it. A switch to another program frees the pointer. A click on the window captures it again. (3) Alt+Enter gives fullscreen. Alt+Enter again gives the window. On a Mac keyboard Alt is the Option key, and F1 can need Fn+F1. Close the window to end.

## Results

Run on the development Mac on 2026-12-26, commit `dc4eaba` (equal to `main`). **Windows not verified** by Claude: the OWNER CHECK covers Windows.

- The `clean` target ran first in `build/debug`, `build/release` and `build/lint`, so each build compiled every file again and the `lint` build ran clang-tidy on the 12 source files of `src`.
- The nine commands, in order: each gave exit 0.
- Tests: `ctest --preset debug` gave `100% tests passed out of 23`, `ctest --preset release` gave `100% tests passed out of 24`.
- Warnings: none. A search for "warning" in the nine logs found three lines, all the same configure message of GLM, `-- GLM: Disable -Wc++98-compat warnings`. It names a compiler flag and is not a warning.
- The three build logs also hold lines such as `c++: error: couldn't create cache file '/var/folders/.../xcrun_db-...' (errno=Operation not permitted)`. They come from the sandbox of Claude, which blocks the cache of `xcrun`. The compile and link steps passed. A build in Terminal should not print them.
- `format` changed no file, and `format-check` gave exit 0.
- T03 changed no code: `git diff --stat main -- src tests tools third_party assets CMakeLists.txt CMakePresets.json` printed nothing.

Not verified by Claude: the checklist. The sandbox of Claude has no display, so Claude did not open the window.
