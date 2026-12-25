# T08 World rendering and camera

Status: todo
Depends on: T03, T07
Read: PLAN sections 4, 5, 6, 7, 10, 11

## Do

brush renderer, grid textures, basic light, first-person camera, interpolation, the map and `World` wired into the app loop, a plain box for every other player, debug line drawing, `setMoveTuning` and the live tuning panel for movement, speed meter.

## Test scenarios

Folder: tests/acceptance/T08-world-rendering-and-camera/
Run: `ctest --preset debug -L T08-world-rendering-and-camera`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] blended positions for `alpha` 0, 0.5 and 1; the camera angles of the human are not blended.
- [ ] [test] The brushes of `arena01` are drawn in at most 20 batches.
- [ ] [manual] `project341 --ticks 1250` in a debug build draws `arena01`, exits with code 0 and logs no `GL error` line.
  - Command: `build/debug/project341 --ticks 1250`.
  - Pass: exit code 0, and no log line contains `GL error`.

## Results

_commands run, output summary, commit_
