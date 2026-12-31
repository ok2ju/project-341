# T42 Release build

Status: done
Depends on: T40, T41
Read: PLAN sections 1, 2, 10

## Do

Started as `blocked`. The owner agreed the crash log design, the version scheme, the macOS architecture and the place where the zips are published on 2026-12-30 (decisions 652 to 656).

version number, icon written by `tools/gen_icon.py` (standard library only), crash log, `THIRD_PARTY.md`, player `README.md`, tagged Windows zip and macOS app zip from CI. Code signing costs money, so the macOS app is ad-hoc signed and not notarized, and the Windows exe is unsigned; the player `README.md` explains how to open them.

## Test scenarios

none

## Acceptance checks

- [x] [manual] tagging a commit produces both zips.
  - Command: push a test tag after the owner confirms, then `gh release view`. The test tag is `v0.1.0-rc1`: `git tag v0.1.0-rc1 && git push origin v0.1.0-rc1`, then `gh release view v0.1.0-rc1 --json assets --jq '.assets[].name'`.
  - Pass: the release holds two zips, `project-341-v0.1.0-rc1-windows-x64.zip` and `project-341-v0.1.0-rc1-macos-arm64.zip`.
- [x] [manual] Every dependency and font licence is listed.
  - Command: compare the `FetchContent_Declare` names in the CMake files with `THIRD_PARTY.md`: `for n in $(grep -oh 'FetchContent_Declare([a-z0-9_]*' CMakeLists.txt third_party/CMakeLists.txt | cut -d'(' -f2) glad JetBrains; do grep -qi "$n" THIRD_PARTY.md || echo "missing $n"; done`.
  - Pass: every name, glad and the font are listed. The command prints nothing.

## Results

Run on the development Mac. The lines marked 2026-12-31 ran on the final code, after the fixes of decision 659. The other lines ran on 2026-12-30 on commit 853ae1f, and the fixes do not touch what they check. CI: run 52937499079 of pull request 45, on commit 5fe87ca, is green in `windows-debug`, `windows-release`, `macos-debug` and `macos-release` (`gh pr checks`, run by the owner on 2026-12-31, because `gh` fails in the sandbox of Claude). The first attempt of `macos-debug` ended after 15 minutes with "The job was not acquired by Runner of type hosted even after multiple attempts", and the rerun passed. It is the first build of the Windows code of the crash handler. The run of the tag `v0.1.0-rc2` is 52937228089, on commit 92136da, with the conclusion `success` (`gh run list`). Commit 5fe87ca changes documents only. The tag `v0.1.0-rc1` is on commit 853ae1f, before the fixes of decision 659. `.scratch/T42-release-build/plan.md` holds the 16 criteria.

Open, for the owner:

- The window title is not checked by a command. Gatekeeper and `open` do not run in the sandbox of Claude. T43 tries both.

Passed:

- Check 1, the release: `gh release view v0.1.0-rc2` shows a prerelease by `github-actions[bot]` with the assets `project-341-v0.1.0-rc2-macos-arm64.zip` and `project-341-v0.1.0-rc2-windows-x64.zip`. The test tag is `v0.1.0-rc2`, because `v0.1.0-rc1` is on the commit before the fixes. Run by the owner on 2026-12-31.
- The released zips (`gh release download v0.1.0-rc2 -D build/t42-rel` by the owner, 2026-12-31): the Windows zip holds `project341.exe`, `assets/` (38 entries, none under `icons/`), `README.md` and `THIRD_PARTY.md`. The macOS zip holds `Project 341.app`, `README.md` and `THIRD_PARTY.md`, and no `._` file. After `unzip`, `codesign --verify --strict` on the app exits with 0, `lipo -archs` gave `arm64` and `otool` gave `minos 26.0`.
- The Windows exe of the release: `llvm-readobj --coff-resources | grep -c -i icon` gave `2`. `llvm-objdump -p` lists ADVAPI32, GDI32, IMM32, KERNEL32, ole32, OLEAUT32, SETUPAPI, SHELL32, USER32, VERSION and WINMM, and no `vcruntime*`, `msvcp*` or `ucrtbased`.
- The symbols: the artifacts of run 52937228089 are `windows-release`, `windows-symbols`, `macos-symbols` and `macos-release` (`gh api .../actions/runs/52937228089/artifacts`, run by the owner on 2026-12-31).
- The crash handler on Windows: in the job `windows-release` of run 52937499079, `crash_log_signal`, `crash_log_terminate`, `crash_log_exception` and `crash_log_fault` passed, and the job ended with `100% tests passed, 0 tests failed out of 1051`. In the job `windows-debug` of the same run, `crash_log_signal`, `crash_log_terminate` and `crash_log_exception` passed, and the job ended with `100% tests passed, 0 tests failed out of 1031`; `crash_log_fault` does not run there, because that build has the sanitizer. So the first stack address of a real access violation lies in the function that crashed (decision 659).
- Check 2, the licences: the command above printed nothing. `THIRD_PARTY.md` lists sdl3, glm, tomlplusplus, doctest (tests only), imgui, stb, miniaudio, glad and JetBrains Mono, the code inside SDL and Dear ImGui, and 14 licence texts copied from the dependency sources.
- `--version`: `build/release/project341 --version` printed `Project 341 0.1.0` with exit code 0, and the time of the log file did not change. Run again on 2026-12-31.
- The version is defined once: `grep -rn '0\.1\.0' src tools tests .github` printed nothing. Run again on 2026-12-31.
- The first log line: `[info] Project 341 0.1.0`. Run again on 2026-12-31.
- The tag check: `v0.1.0 v0.1.0-rc1 v0.2.0 0.1.0 v0.1.01 v0.1.0rc1` gave the exit codes `0 0 1 1 1 1`.
- The crash handler: `ctest --preset debug -R crash_log` and `ctest --preset release -R crash_log` each gave `100% tests passed out of 5` (a raised signal, `std::terminate`, a real memory fault, a compiler trap, and a fault with a closed pipe as stderr). Run on 2026-12-31.
- The function that crashed is in the block (decision 659): in `crash_log_fault` the first stack address lies in `faultHere` of `tests/crash_child.cpp`. In the debug build it was `0x22f8` after `base`, and `nm -n` gives `faultHere` the range `0x2288` to `0x2308`.
- A closed pipe as stderr (decision 659): `crash_log_pipe` passes. With the line that ignores `SIGPIPE` removed, it failed. Run on 2026-12-31.
- The zip keeps the signature (decision 659): `ditto -c -k --norsrc --noextattr build/t42-app <zip>`, then `unzip`: no `._` file, and `codesign --verify --strict` on the unpacked app exits with 0. Run on 2026-12-31. Whether the files of the CI runner carry an extended attribute is not known.
- A failed rename of the old log (decision 659): the test "sample: logOpenFileKeepPrevious keeps the old lines when the rename fails" puts a folder in the place of the previous log and passes. With the append mode removed, it failed. Run on 2026-12-31.
- A crash of the game: `build/release/project341 --headless --ticks 100000000 --seed 1`, then `kill -SEGV` after 2 seconds. Exit code 3, and the log ends with the five `[crash]` lines: `Project 341 0.1.0`, `os macOS 27.2.1 arm64`, `code SIGSEGV`, `base 0x...`, `stack 0x... ...`. `atos -o build/release/project341 -l <base> <addresses>` printed 13 lines, 11 of them with a `p341::` name, with file and line. The first is the instruction that the signal interrupted, in the navigation search; then two frames of the handler and one of the system; then the callers from the navigation search up to `runApp`. Run on 2026-12-31.
- A restart keeps the block: after the next start, `grep -c '^\[crash\]' project341.previous.log` gave `5`. Run on 2026-12-31.
- The icon: `python3 tools/gen_icon.py <folder>` gave the same bytes as `assets/icons/icon.ico` and `icon.icns` (`cmp`). `iconutil -c iconset assets/icons/icon.icns` exits with 0. The script imports `math`, `struct`, `sys`, `zlib` and `pathlib` only.
- The macOS app: `cmake --install build/release --prefix build/t42-app --component app`, `codesign --force --sign -`, then `codesign --verify --strict` exits with 0. `lipo -archs` gave `arm64`, `plutil -lint` gave `OK`. Started from the folder `/`, the executable inside the app ran `--headless --ticks 1250 --seed 1` with exit code 0 and printed the report, so it finds `assets/` in `Contents/Resources`. Run on 2026-12-31, on a new install of the final build.
- The install component `game` holds `project341`, `assets/` without `icons/`, `README.md` and `THIRD_PARTY.md`.
- The workflow: `grep -c 'contents: write' .github/workflows/ci.yml` gave `1`, and `grep -c -i 'project.\{0,1\}341'` gave `0`. Ruby's YAML parser reads the file and lists the jobs `windows`, `macos` and `release`. Run again on 2026-12-31.
- The oldest macOS is 26.0 (owner answer of 2026-12-31, decision 660; the first answer was macOS 14, and a build with that target fails at `src/map/map.cpp:93`: `'from_chars' is unavailable: introduced in macOS 26.0`). `otool -l` on the executable of `build/t42-app` printed `minos 26.0`, and `Info.plist` holds `LSMinimumSystemVersion` `26.0`.
- The owner answers: `grep -c 'owner answer; T42' docs/DECISIONS.md` gave `7`: the five of 2026-12-30 and decisions 660 and 661.
- All tests on the Mac: `ctest --preset debug` gave `100% tests passed out of 1034`, `ctest --preset release` gave `100% tests passed out of 1053` (run on 2026-12-31, on the final code). No build printed a compiler warning. `format-check` and the `lint` build: exit 0.
- The log checks ran with `CFFIXED_USER_HOME` set to a folder under `$TMPDIR`, because the sandbox of Claude cannot write to `~/Library/Application Support` (decision 658).
- No locked test changed. PLAN 1, 10 and 11 and ADR 4 and 12 got the text that the owner approved, and the requirements table of ADR 2 got the line of decision 661.
- Decisions 652 to 661 in `docs/DECISIONS.md`.
