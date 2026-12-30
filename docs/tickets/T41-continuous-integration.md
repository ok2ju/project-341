# T41 Continuous integration

Status: done
Depends on: T40
Read: PLAN sections 2, 11

## Do

GitHub Actions for macOS and Windows, debug and release. `.github/workflows/windows.yml` already builds and tests on Windows (decision 187): extend it. Upload a Windows release zip with the `.exe` and `assets/`. Link the MSVC runtime statically. Cache the dependency builds: macOS runner minutes are billed at about ten times the Linux rate. One macOS job also runs `format-check` and the `lint` build. The release jobs run the `slow` tests.

## Test scenarios

none

## Acceptance checks

- [x] [manual] all jobs are green.
  - Command: `gh run list --commit <sha> --json conclusion`.
  - Pass: every job is `success`.
- [x] [manual] The zip contains no debug DLL dependency.
  - Command: `llvm-objdump -p project341.exe`, then search the output for `DLL Name`.
  - Pass: no `vcruntime*`, `msvcp*` or `ucrtbased` name.

OWNER: make the CI checks required on `main`, if the GitHub plan allows it.

## Results

Run on 2026-12-30. Local checks on the development Mac, CI on pull request #44 (https://github.com/ok2ju/project-341/pull/44). `gh` fails in the sandbox of Claude, so the owner ran every `gh` command and saved the logs and the artifact under `build/`. Claude read those files.

- Check 1, all jobs green: run 52817873449 on commit 74114d8. `gh run view 52817873449 --json jobs --jq '.jobs[] | .name + " " + .conclusion'` gave `macos-debug success`, `macos-release success`, `windows-debug success`, `windows-release success`. The same run was started again in full for the cache check, and all four jobs were `success` again.
  - Its first attempt cancelled `macos-debug` after 15 minutes: "The job was not acquired by Runner of type hosted even after multiple attempts". That is the capacity of GitHub, not the workflow. `gh run rerun 52817873449 --failed` ran the job, and it passed.
  - The run before it, 52801532481 on a155ddd, was red on Windows in two files that the night tickets had never built there (decision 650). `main` at 0927db2 was red on Windows for the same reason.
- Check 2, the zip: `gh run download 52817873449 -n windows-release -D build/t41-zip`, then `/opt/homebrew/opt/llvm@23/bin/llvm-objdump -p build/t41-zip/project341.exe | grep 'DLL Name'`. The names are ADVAPI32, GDI32, IMM32, KERNEL32, ole32, OLEAUT32, SETUPAPI, SHELL32, USER32, VERSION and WINMM. No `vcruntime*`, `msvcp*`, `ucrtbased` or `api-ms-win-crt*` name.
- The zip holds `project341.exe` and `assets/`. `diff -r -x .gitkeep assets build/t41-zip/assets` printed nothing.
- The install component: `cmake --install build/release --prefix build/t41-stage --component game` on the Mac gave a folder with `assets` and `project341` only.
- The `slow` tests: the log of the run has `team A won 20 of 20 matches` once in `macos-release` and once in `windows-release`, and no such line in a debug job.
- The style checks: in `macos-debug` the steps `Format check`, `Lint` and `Line endings` are `success`. The job printed `Homebrew clang-format version 23.1.7`. The development Mac has 23.1.8: the same major version, one patch apart.
- The dependency cache:
  - Local trial in a copy of the repository: the first release build compiled 251 files of SDL3. A second build with only the cached paths and new file times compiled 0 files under `_deps/`, and `ctest --preset release` passed.
  - CI: in the second full run each job printed `Cache restored from key: deps-<system>-<preset>-<image version>-<hash>` and compiled 0 files under `_deps`. The build steps went from 622 to 340 on Windows, from 604 to 340 in `macos-release` and from 1208 to 680 in `macos-debug`, which also holds the lint build.
  - The cache does not show in the job time. The second run was slower in every job: 25.8 against 24.1 minutes for `macos-debug`, 13.6 against 12.2 for `macos-release`, 24.2 against 18.5 for `windows-debug`, 20.8 against 13.8 for `windows-release`. Its tests alone took 16 % to 55 % longer on the same commit, so the machines of that run were slower. The dependency files are C and compile fast. Most of a job is the tests: about 8 to 18 minutes. `docs/BACKLOG.md` has an entry for that.
- Compiler warnings in CI: 0 in all four jobs. The run before had 272 lines `Command line warning D9025` in each Windows job (decision 651).
- No job names the preset `timing`: `grep -c timing .github/workflows/ci.yml` gave `0`.
- All tests on the Mac, on the final code: `ctest --preset debug` gave `100% tests passed out of 1026`, `ctest --preset release` gave `100% tests passed out of 1045`. No build printed a compiler warning. `format-check` and the `lint` build: exit 0.
- Changes outside the workflow: `src/app/menu.cpp` and the doctest option (decision 650), the `/W3` of SDL on MSVC (decision 651). No locked test changed.
- Decisions 646 to 651 in `docs/DECISIONS.md`.
- Commits on branch `T41-continuous-integration`: a155ddd, 74114d8, and the commit of this text.
- The OWNER line above is open: required checks on `main`.
