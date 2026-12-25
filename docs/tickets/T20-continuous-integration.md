# T20 Continuous integration

Status: todo
Depends on: T19
Read: PLAN sections 2, 11

## Do

GitHub Actions for macOS and Windows, debug and release. Upload a Windows release zip with the `.exe` and `assets/`. Link the MSVC runtime statically. Cache the dependency builds: macOS runner minutes are billed at about ten times the Linux rate. One macOS job also runs `format-check` and the `lint` build. The release jobs run the T16 match test.

PLAN lines outside section 12 that name T20, copied word for word:

- Section 11: Until T20 is done there is no CI. Every check runs on the development Mac. The owner builds on Windows by hand with `docs/BUILDING.md`, at least before each OWNER CHECK that names Windows. A ticket's results MUST say that Windows was not verified.
- Section 11: Each check gives the same result for the same commit on any machine. Once T20 is done, CI runs all of them and fails on any finding.
- Section 11: From T02 on, each ticket's acceptance tests are written before its code (`CLAUDE.md` gives the steps). They live in `tests/acceptance/<ticket>/`, where `<ticket>` is the ticket's file name without `.md`. Each folder builds its own test program, so a test for code that does not exist yet breaks only that program. T01 and T20 have no acceptance tests: T01 creates the test runner, and T20's checks are CI results.

## Do not

_None listed in PLAN section 12._

## Files expected to change

_None listed in PLAN section 12._

## Test scenarios

none

## Acceptance checks

- [ ] all jobs green
  - Command: _todo_
- [ ] The zip contains no debug DLL dependency
  - Command: _todo_

OWNER: make the CI checks required on `main`, if the GitHub plan allows it.

## Results

_commands run, output summary, commit_
