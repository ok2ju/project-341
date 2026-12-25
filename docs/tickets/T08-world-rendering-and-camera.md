# T08 World rendering and camera

Status: todo
Depends on: T03, T07
Read: PLAN sections 4, 5, 6, 7, 10

## Do

brush renderer, grid textures, basic light, first-person camera, interpolation, the map and `World` wired into the app loop, a plain box for every other player, debug line drawing, live tuning panel for movement, speed meter.

## Test scenarios

Folder: tests/acceptance/T08-world-rendering-and-camera/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] blended positions for `alpha` 0, 0.5 and 1; the view angles are not blended.
- [ ] [manual] `arena01` renders with no OpenGL errors in a debug run.
  - Command: _todo_
- [ ] [manual] Brushes are drawn in at most 20 draw calls.
  - Command: _todo_

## Results

_commands run, output summary, commit_
