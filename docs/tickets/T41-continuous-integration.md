# T41 Continuous integration

Status: todo
Depends on: T40
Read: PLAN sections 2, 11

## Do

GitHub Actions for macOS and Windows, debug and release. `.github/workflows/windows.yml` already builds and tests on Windows (decision 187): extend it. Upload a Windows release zip with the `.exe` and `assets/`. Link the MSVC runtime statically. Cache the dependency builds: macOS runner minutes are billed at about ten times the Linux rate. One macOS job also runs `format-check` and the `lint` build. The release jobs run the `slow` tests.

## Test scenarios

none

## Acceptance checks

- [ ] [manual] all jobs are green.
  - Command: `gh run list --commit <sha> --json conclusion`.
  - Pass: every job is `success`.
- [ ] [manual] The zip contains no debug DLL dependency.
  - Command: `llvm-objdump -p project341.exe`, then search the output for `DLL Name`.
  - Pass: no `vcruntime*`, `msvcp*` or `ucrtbased` name.

OWNER: make the CI checks required on `main`, if the GitHub plan allows it.

## Results

_commands run, output summary, commit_
