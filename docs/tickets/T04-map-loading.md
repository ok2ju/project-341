# T04 Map loading

Status: todo
Depends on: T03
Read: PLAN sections 5, 7

## Do

Valve 220 parser, brush faces, the entities and map errors of section 7, `tools/gen_arena01.py`, committed `arena01.map`, fixture maps for tests.

## Test scenarios

Folder: tests/acceptance/T04-map-loading/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] a box gives 6 faces and 8 vertices; a ramp gives correct normals; broken files return an error with a line number and do not crash.
- [ ] [test] Every map error of section 7.
- [ ] [test] `arena01` has 5 spawn points per side, 1 zone, 2 lane points and 1 jump pad.
- [ ] [manual] Running `gen_arena01.py` gives the committed file byte for byte.
  - Command: _todo_

## Results

_commands run, output summary, commit_
