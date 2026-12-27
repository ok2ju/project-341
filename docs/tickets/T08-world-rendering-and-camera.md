# T08 World rendering and camera

Status: done
Depends on: T03, T07
Read: PLAN sections 4, 5, 6, 7, 10, 11

## Do

brush renderer, grid textures, basic light, first-person camera, interpolation, the map and `World` wired into the app loop, a plain box for every other player, debug line drawing, `setMoveTuning` and the live tuning panel for movement, speed meter.

## Test scenarios

Folder: tests/acceptance/T08-world-rendering-and-camera/
Run: `ctest --preset debug -L T08-world-rendering-and-camera`

The column "Today" is the state before the code. The criteria are those of the plan of this ticket.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| blend: alpha 0 and 0.5 and 1 give the previous and the middle and the current origin | A1, worries "wrong state or alpha", "camera angles lag" | fails: `blend_test.cpp:3:10: fatal error: 'render/camera.h' file not found` | step 3 |
| boxes: every living player but the viewer gets a box | R1 | fails: same file, `'render/camera.h' file not found` | step 3 |
| camera: the eye height blends over a crouch change | R2 | fails: same file, `'render/camera.h' file not found` | step 3 |
| view: the view vectors and the eye heights follow PLAN 5 | R3 | fails: `camera_test.cpp:3:10: fatal error: 'render/camera.h' file not found` (then `sim/view.h`) | step 2 |
| view matrix: forward goes to -Z and right to +X and up to +Y and the eye to the origin | R4, worry "the view matrix mixes the axes" | fails: same file, `'render/camera.h' file not found` | step 3 |
| projection: the vertical angle is the same for every window shape | R5, worry "the field of view changes with the window shape" | fails: same file, `'render/camera.h' file not found` | step 3 |
| mesh: arena01 gives at most 20 batches and n - 2 triangles for each face that is not sky | A2, worry "a face is missing, doubled or inside out" | fails: `mesh_test.cpp:4:10: fatal error: 'render/material.h' file not found` | step 3 |
| mesh: a fixture map gives one batch per material and no sky face | R6, worries "a face is missing, doubled or inside out", "a sky face is drawn" | fails: same file, `'render/material.h' file not found` | step 3 |
| materials: each name gives its material and each material its own grid texture | R7 | fails: same file, `'render/material.h' file not found` | step 3 |
| clock: alpha is the part of a tick that is left after advance | R8 | fails: `match_test.cpp:4:10: fatal error: 'app/match.h' file not found` | step 4 |
| tuning: setMoveTuning changes the speed of the next ticks and keeps the hash | R9, worry "a tuning value does not reach the simulation" | fails: same file, `'app/match.h' file not found` | step 2 |
| match: start loads the map and the players of the options or returns the error | R10 starts, worry "wrong map or players" | fails: same file, `'app/match.h' file not found` | step 4 |
| match: tick keeps the state before it and sends the command to slot 0 only | R10 ticks, worry "wrong commands" | fails: same file, `'app/match.h' file not found` | step 4 |
| match: setMoveTuning reaches the world | worry "a tuning value does not reach the simulation", through `Match` | fails: same file, `'app/match.h' file not found` | step 4 |
| debug: the speed meter shows the horizontal speed and a box gives its 12 edges | R11 | fails: `debug_test.cpp:3:10: fatal error: 'render/debug_lines.h' file not found` | step 4 |

## Acceptance checks

- [x] [test] blended positions for `alpha` 0, 0.5 and 1; the camera angles of the human are not blended.
  - Command: `ctest --preset debug -L T08-world-rendering-and-camera`.
- [x] [test] The brushes of `arena01` are drawn in at most 20 batches.
  - Command: `ctest --preset debug -L T08-world-rendering-and-camera`.
- [x] [manual] `project341 --ticks 1250` in a debug build draws `arena01`, exits with code 0 and logs no `GL error` line.
  - Command: `build/debug/project341 --ticks 1250`.
  - Pass: exit code 0, and no log line contains `GL error`.

## Results

Run on the development Mac on 2026-12-27. Windows: CI run on pull request #14, see below.

- Tests of the ticket: `ctest --preset debug -L T08-world-rendering-and-camera` gave `100% tests passed out of 16`.
- All tests: `ctest --preset debug` gave `100% tests passed out of 154`, `ctest --preset release` gave `100% tests passed out of 157`. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- `git diff 0ba1dce -- tests/acceptance/T08-world-rendering-and-camera/` printed nothing. Commit 0ba1dce is the unlock of decision 230. Against the first tests commit 71221e8 it adds two `#include` lines and nothing else.
- The tuning panel is in the release build: `nm -C build/release/project341 | grep -c drawMoveTuningPanel` gave 1.
- Tests outside the locked folder: `tests/overlay_test.cpp`, written after review round 1. It types a value into each field of the tuning panel and checks that only that field changes. It fails when a row names the wrong field, and when a typed `nan` gets through.
- The runs in the window, with the code after the fixes of review round 1 (decision 229), by the owner in Terminal, because the sandbox of Claude has no display:
  - `boost01` with `--team-size 2`: exit code 0, no `GL error` line, `players=4`.
  - `--bots 0`: exit code 0, no `GL error` line, `players=1`.
  - release: exit code 0, `players=10`. A release build never logs OpenGL errors.
  - `--ticks 1250` in debug: exit code 0, no `GL error` line. The log has `match: map=arena01 players=10`, `world mesh: batches=5 triangles=496` and `ticks=1250 frames=2397`.
- In place of the window, Claude drew frames of `arena01` and `boost01` off-screen with a throwaway program. It used the real `Match`, `Renderer` and panels in a debug build, with the overlay open too, and logged no `GL error` line. `arena01` has 5 batches and 496 triangles. This does not replace the window run.
- Those pictures lacked the floor at some view angles. The cause is the software renderer of Apple, which loses triangles that cross the edge of the view. A bare OpenGL program without the code of this project lost them too. With the triangles clipped before the draw call, no floor pixel was missing at 24 view angles. Whether the floor is complete on a graphics card is for the owner to see.
- Windows CI: run 52101542740 on commit 4ee8b0f ended with `success` in `windows-debug` and `windows-release` (https://github.com/ok2ju/project-341/actions/runs/52101542740). Each job configures, builds and runs `ctest`, and opens no window. Claude read the result of the jobs, not their logs. The first run, 52100478682 on commit c85cb0f, failed because two test files lacked an include (decision 230).
- Commits: c85cb0f, 0ba1dce for the unlock and 4ee8b0f on branch `T08-world-rendering-and-camera`, merged to `main` as e6b7e4c (#14).

The commands of the window runs. Each one passes with exit code 0, and each debug run with no `GL error` line:

```
build/debug/project341 --ticks 1250
build/debug/project341 --map boost01 --team-size 2 --ticks 250    # the match line has players=4
build/debug/project341 --bots 0 --ticks 250                       # the match line has players=1
build/release/project341 --ticks 250
```
