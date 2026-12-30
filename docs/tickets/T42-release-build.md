# T42 Release build

Status: in-progress
Depends on: T40, T41
Read: PLAN sections 1, 2, 10

## Do

Started as `blocked`. The owner agreed the crash log design, the version scheme, the macOS architecture and the place where the zips are published on 2026-12-30 (decisions 652 to 656).

version number, icon written by `tools/gen_icon.py` (standard library only), crash log, `THIRD_PARTY.md`, player `README.md`, tagged Windows zip and macOS app zip from CI. Code signing costs money, so the macOS app is ad-hoc signed and not notarized, and the Windows exe is unsigned; the player `README.md` explains how to open them.

## Test scenarios

none

## Acceptance checks

- [ ] [manual] tagging a commit produces both zips.
  - Command: push a test tag after the owner confirms, then `gh release view`. The test tag is `v0.1.0-rc1`: `git tag v0.1.0-rc1 && git push origin v0.1.0-rc1`, then `gh release view v0.1.0-rc1 --json assets --jq '.assets[].name'`.
  - Pass: the release holds two zips, `project-341-v0.1.0-rc1-windows-x64.zip` and `project-341-v0.1.0-rc1-macos-arm64.zip`.
- [x] [manual] Every dependency and font licence is listed.
  - Command: compare the `FetchContent_Declare` names in the CMake files with `THIRD_PARTY.md`: `for n in $(grep -oh 'FetchContent_Declare([a-z0-9_]*' CMakeLists.txt third_party/CMakeLists.txt | cut -d'(' -f2) glad JetBrains; do grep -qi "$n" THIRD_PARTY.md || echo "missing $n"; done`.
  - Pass: every name, glad and the font are listed. The command prints nothing.

## Results

Run on 2026-12-30 on the development Mac, on the final code of the branch `T42-release-build`. Windows not verified: the branch and the tag are not pushed yet, so no CI run exists. `.scratch/T42-release-build/plan.md` holds the 16 criteria.

Open, for the owner:

- **The oldest macOS.** The owner answer was macOS 14. A build with that target fails: `src/map/map.cpp:93: error: 'from_chars' is unavailable: introduced in macOS 26.0`. The code now sets 26.0 (decision 657), so the criterion "`minos 14.0`" is not met as written: `otool` prints `minos 26.0`. The owner decides between 26.0 and a new number parser in the map loader.
- **Push the branch and the tag `v0.1.0-rc1`.** Six criteria wait for that run: check 1 above, the files of both released zips and the signature of the app after the download, the icon and the DLL list of the Windows exe, the artifacts `windows-symbols` and `macos-symbols`, and the three `crash_log` tests on Windows. The Windows code of the crash handler, the icon resource and the MSVC debug information flags have never been built.
- The window title is not checked by a command. Gatekeeper and `open` do not run in the sandbox of Claude. T43 tries both.

Passed:

- Check 2, the licences: the command above printed nothing. `THIRD_PARTY.md` lists sdl3, glm, tomlplusplus, doctest (tests only), imgui, stb, miniaudio, glad and JetBrains Mono, the code inside SDL and Dear ImGui, and 14 licence texts copied from the dependency sources.
- `--version`: `build/release/project341 --version` printed `Project 341 0.1.0` with exit code 0, and the time of the log file did not change.
- The version is defined once: `grep -rn '0\.1\.0' src tools tests .github` printed nothing.
- The first log line: `[info] Project 341 0.1.0`.
- The tag check: `v0.1.0 v0.1.0-rc1 v0.2.0 0.1.0 v0.1.01 v0.1.0rc1` gave the exit codes `0 0 1 1 1 1`.
- The crash handler: `ctest --preset debug -R crash_log` and `ctest --preset release -R crash_log` each gave `100% tests passed out of 2` (a signal and `std::terminate`).
- A crash of the game: `build/release/project341 --headless --ticks 100000000 --seed 1`, then `kill -SEGV` after 2 seconds. Exit code 3, and the log ends with the five `[crash]` lines: `Project 341 0.1.0`, `os macOS 27.2.1 arm64`, `code SIGSEGV`, `base 0x...`, `stack 0x... ...`. `atos -o build/release/project341 -l <base> <addresses>` printed 10 lines with a `p341::` name, with file and line, from `runApp` down to the navigation search.
- A restart keeps the block: after the next start, `grep -c '^\[crash\]' project341.previous.log` gave `5`.
- The icon: `python3 tools/gen_icon.py <folder>` gave the same bytes as `assets/icons/icon.ico` and `icon.icns` (`cmp`). `iconutil -c iconset assets/icons/icon.icns` exits with 0. The script imports `math`, `struct`, `sys`, `zlib` and `pathlib` only.
- The macOS app: `cmake --install build/release --prefix build/t42-app --component app`, `codesign --force --sign -`, then `codesign --verify --strict` exits with 0. `lipo -archs` gave `arm64`, `plutil -lint` gave `OK`. Started from the folder `/`, the executable inside the app ran `--headless --ticks 1250 --seed 1` with exit code 0 and printed the report, so it finds `assets/` in `Contents/Resources`.
- The install component `game` holds `project341`, `assets/` without `icons/`, `README.md` and `THIRD_PARTY.md`.
- The workflow: `grep -c 'contents: write' .github/workflows/ci.yml` gave `1`, and `grep -c -i 'project.\{0,1\}341'` gave `0`. Ruby's YAML parser reads the file and lists the jobs `windows`, `macos` and `release`.
- The owner answers: `grep -c 'owner answer; T42' docs/DECISIONS.md` gave `5`.
- All tests on the Mac: `ctest --preset debug` gave `100% tests passed out of 1029`, `ctest --preset release` gave `100% tests passed out of 1048`. No build printed a compiler warning. `format-check` and the `lint` build: exit 0.
- The log checks ran with `CFFIXED_USER_HOME` set to a folder under `$TMPDIR`, because the sandbox of Claude cannot write to `~/Library/Application Support` (decision 658).
- No locked test changed. PLAN 1, 10 and 11 and ADR 4 and 12 got the text that the owner approved.
- Decisions 652 to 658 in `docs/DECISIONS.md`.
