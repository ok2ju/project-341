# T02 Window, input and main loop

Status: done
Depends on: T01
Read: PLAN sections 1, 4, 5, 11

## Do

SDL3 window, OpenGL 4.1 context, fixed-step loop, raw mouse, the mouse release rule of section 4, `UserCmd` creation with every button of section 4, fullscreen toggle, ImGui overlay with frame and tick times, a message box for a fatal error at startup, parsing of the flags `--map`, `--team-size`, `--bots`, `--skill`, `--skill-a`, `--skill-b`, `--seed`, `--rounds`, `--ticks` and `--quality`, the exit after `--ticks N` in a run with a window.

## Test scenarios

Folder: tests/acceptance/T02-window-input-and-main-loop/
Run: `ctest --preset debug -L T02-window-input-and-main-loop`

The column "Today" is the state before the code. "Criterion" is the number in `.scratch/T02-window-input-and-main-loop/plan.md`, and "Green at" is the step of that plan.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| options: each flag parses to its value and no flag gives the defaults | 4 | fails: `'app/options.h' file not found` | step 2 |
| options: a bad value or an unknown flag is an error that names the flag | 5 | fails: `'app/options.h' file not found` | step 2 |
| options: --skill-a and --skill-b win over --skill in every order | 6, worry 3 | fails: `'app/options.h' file not found` | step 2 |
| input: each button action sets exactly its bit while held and no bit after release | 7 | fails: `'app/input.h' file not found` | step 3 |
| input: forward and right follow the four move actions | 9 | fails: `'app/input.h' file not found` | step 3 |
| input: a weapon key gives its slot in the next command only | 10 | fails: `'app/input.h' file not found` | step 3 |
| input: the default keys and mouse buttons give their actions | 11 | fails: `'app/input.h' file not found` | step 3 |
| input: the mouse turns the view and the pitch stops at kMaxPitch | 12 | fails: `'app/input.h' file not found` | step 3 |
| input: the mouse is captured only with the overlay closed and focus and no menu | 13 | fails: `'app/input.h' file not found` | step 3 |
| loop: one second runs kTickRate ticks at 30 and 60 and 1000 FPS | 1, worry 1 | fails: `'app/input.h' file not found` | step 3 |
| loop: a one second stall runs kMaxTicksPerFrame ticks and drops the rest | 2 | fails: `'app/input.h' file not found` | step 3 |
| loop: a press and release between two ticks gives the fire bit in the next command | 3, worry 2 | fails: `'app/input.h' file not found` | step 3 |
| loop: a frame runs no more ticks than maxTicks | 15 | fails: `'app/input.h' file not found` | step 3 |
| loop: the frame limit waits for the rest of the frame | 14 | fails: `'app/input.h' file not found` | step 3 |

## Acceptance checks

- [x] [test] loop logic with a fake clock that returns absolute timestamps, with frame `i` at `round(i × 1e9 / fps)` ns: 1 s gives 125 ticks at 30, 60 and 1000 FPS; a 1 s stall runs 10 ticks; a short button press is not lost.
  - Command: `ctest --preset debug -L T02-window-input-and-main-loop`.
- [x] [test] Every flag parses to its value, and a value outside its range is an error; `--skill-a` and `--skill-b` win over `--skill` in any order.
  - Command: `ctest --preset debug -L T02-window-input-and-main-loop`.
- [x] [test] Held keys and latched presses give the right `UserCmd` buttons.
  - Command: `ctest --preset debug -L T02-window-input-and-main-loop`.
- [x] [manual] `project341 --ticks 1250` in a debug build opens the window, exits with code 0 and logs no `GL error` line.
  - Command: `build/debug/project341 --ticks 1250`.
  - Pass: exit code 0, and no log line contains `GL error`.

## Results

Run on the development Mac on 2026-12-26. **Windows not verified**: there is no CI until T41, and T03 is the first ticket that builds on Windows.

- Tests of the ticket: `ctest --preset debug -L T02-window-input-and-main-loop` gave `100% tests passed out of 15`: the 14 cases above and the build check.
- All tests: `ctest --preset debug` gave `100% tests passed out of 23`, `ctest --preset release` gave `100% tests passed out of 24`. No build printed a compiler warning.
- Tests outside the locked folder, added after review round 1: `tests/input_test.cpp` (Fire and Zoom are released with the mouse, the newest weapon press wins) and `tests/options_test.cpp` (a partly numeric value, an empty map name, a flag in place of the map name). Each rule was broken once in the code, and its test failed.
- `format-check` and the `lint` build: exit 0.
- `git diff dfa926b -- tests/acceptance/T02-window-input-and-main-loop/` printed nothing.
- A bad flag: `build/debug/project341 --team-size 9` gave exit 1 and `[error] --team-size needs a number from 1 to 5, not "9"`.
- A start with no OpenGL: `SDL_VIDEO_DRIVER=dummy build/debug/project341 --ticks 10` gave exit 1 and one `[error]` line, `the window does not open: OpenGL support is either not configured in SDL or not available in current SDL video driver (dummy) or platform`.
- No hard-coded name: `grep -rnE '"(Project 341|project341|project-341)"' src --include='*.h' --include='*.cpp'` printed nothing.
- The window run, repeated after the review fixes, by the owner in Terminal, because the sandbox of Claude has no display: `build/debug/project341 --ticks 1250` gave exit 0, no `GL error` line, `[info] OpenGL 4.1 Metal - 91.7` and `[info] ticks=1250 frames=2466`. The frame limit of 250 allows 2500 frames in 10 s.
- The `GL error` line works: a build with `glEnable(0)` in `clearFrame` logged 11 lines in a run of 10 ticks, such as `[error] GL error 1280 in glEnable`. The source was restored before the other checks.
- Commit: on branch `T02-window-input-and-main-loop`, after the tests commit dfa926b.

Not verified by any command:

- Alt+Enter, and the capture and release of the mouse. The checklist of the T03 gate covers both.
- The message box on macOS and the two times in the overlay. No later gate has them on its checklist, so the owner looks at them in this ticket.
- The path from an SDL event to the `UserCmd` in `src/app/app.cpp`. The tests cover the functions it calls. T02 has no world, so `onTick` drops the command and nothing on the screen shows it.
- A relative mouse mode that SDL refuses to change. `app` logs it once and tries again in every frame.

Known limit: on macOS the mouse has the pointer acceleration of the system (decision 185).
