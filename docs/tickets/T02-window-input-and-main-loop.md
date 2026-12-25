# T02 Window, input and main loop

Status: todo
Depends on: T01
Read: PLAN sections 1, 4, 5, 11

## Do

SDL3 window, OpenGL 4.1 context, fixed-step loop, raw mouse, `UserCmd` creation, fullscreen toggle, ImGui overlay with frame and tick times, parsing of the `--map`, `--bots`, `--skill` and `--seed` flags.

PLAN lines outside section 12 that name T02, copied word for word:

- Section 11: From T02 on, each ticket's acceptance tests are written before its code (`CLAUDE.md` gives the steps). They live in `tests/acceptance/<ticket>/`, where `<ticket>` is the ticket's file name without `.md`. Each folder builds its own test program, so a test for code that does not exist yet breaks only that program. T01 and T20 have no acceptance tests: T01 creates the test runner, and T20's checks are CI results.

## Do not

_None listed in PLAN section 12._

## Files expected to change

_None listed in PLAN section 12._

## Test scenarios

Folder: tests/acceptance/T02-window-input-and-main-loop/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

loop logic is unit tested with a fake clock that returns absolute timestamps, with frame `i` at `round(i × 1e9 / fps)` ns:

- [ ] 1 s gives 125 ticks at 30, 60 and 1000 FPS
  - Command: _todo_
- [ ] a 1 s stall runs 10 ticks
  - Command: _todo_
- [ ] a short button press is not lost
  - Command: _todo_

## Results

_commands run, output summary, commit_
