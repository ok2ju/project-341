# T41 Continuous integration

Status: todo
Depends on: T40
Read: PLAN sections 2, 11

## Do

GitHub Actions for macOS and Windows, debug and release. Upload a Windows release zip with the `.exe` and `assets/`. Link the MSVC runtime statically. Cache the dependency builds: macOS runner minutes are billed at about ten times the Linux rate. One macOS job also runs `format-check` and the `lint` build. The release jobs run the `slow` tests.

## Test scenarios

none

## Acceptance checks

- [ ] [manual] all jobs are green.
  - Command: _todo_
- [ ] [manual] The zip contains no debug DLL dependency.
  - Command: _todo_

OWNER: make the CI checks required on `main`, if the GitHub plan allows it.

## Results

_commands run, output summary, commit_
