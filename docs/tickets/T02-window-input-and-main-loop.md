# T02 Window, input and main loop

Status: todo
Depends on: T01
Read: PLAN sections 1, 4, 5, 11

## Do

SDL3 window, OpenGL 4.1 context, fixed-step loop, raw mouse, the mouse release rule of section 4, `UserCmd` creation with every button of section 4, fullscreen toggle, ImGui overlay with frame and tick times, a message box for a fatal error at startup, parsing of the flags `--map`, `--team-size`, `--bots`, `--skill`, `--skill-a`, `--skill-b`, `--seed`, `--rounds`, `--ticks` and `--quality`, the exit after `--ticks N` in a run with a window.

## Test scenarios

Folder: tests/acceptance/T02-window-input-and-main-loop/
Run: `ctest --preset debug -L T02-window-input-and-main-loop`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] loop logic with a fake clock that returns absolute timestamps, with frame `i` at `round(i × 1e9 / fps)` ns: 1 s gives 125 ticks at 30, 60 and 1000 FPS; a 1 s stall runs 10 ticks; a short button press is not lost.
- [ ] [test] Every flag parses to its value, and a value outside its range is an error; `--skill-a` and `--skill-b` win over `--skill` in any order.
- [ ] [test] Held keys and latched presses give the right `UserCmd` buttons.
- [ ] [manual] `project341 --ticks 1250` in a debug build opens the window, exits with code 0 and logs no `GL error` line.
  - Command: `build/debug/project341 --ticks 1250`.
  - Pass: exit code 0, and no log line contains `GL error`.

## Results

_commands run, output summary, commit_
