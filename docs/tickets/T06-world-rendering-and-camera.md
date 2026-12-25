# T06 World rendering and camera

Status: todo
Depends on: T02, T05
Read: PLAN sections 4, 5, 6, 7, 10

## Do

brush renderer, grid textures, basic light, first-person camera, interpolation, live tuning panel for movement, speed meter.

PLAN lines outside section 12 that name T06, copied word for word:

- Section 6: These values live in one `MoveTuning` struct, so the T06 tuning panel can change them between ticks. The panel exists in every build and opens with the debug overlay key. Its values are never saved: the owner writes final values into this table.

## Do not

_None listed in PLAN section 12._

## Files expected to change

_None listed in PLAN section 12._

## Test scenarios

Folder: tests/acceptance/T06-world-rendering-and-camera/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] arena01 renders with no OpenGL errors in a debug run
  - Command: _todo_
- [ ] brushes are drawn in at most 20 draw calls
  - Command: _todo_
- [ ] OWNER CHECK: the mouse feels direct on macOS and Windows; walking, strafe-jumping, ramps and the jump pad feel right. **Do not start Milestone 3 until this is approved.**

## Results

_commands run, output summary, commit_
