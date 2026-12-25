# T04 Map loading

Status: todo
Depends on: T03
Read: PLAN sections 5, 7, 11

## Do

Valve 220 parser, brush faces, the entities and the `loadMap` errors of section 7, `tools/gen_arena01.py`, the committed `arena01.map` and `arena01.rules.toml`, the committed `boost01.map`, the shared fixture maps in `tests/support/maps/`.

## Test scenarios

Folder: tests/acceptance/T04-map-loading/
Run: `ctest --preset debug -L T04-map-loading`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] a box gives 6 faces and 8 vertices; a ramp gives correct normals; broken files return an error with a line number and do not crash.
- [ ] [test] Every `loadMap` error of section 7; an entity of an unknown class is skipped.
- [ ] [test] `arena01` has 5 spawn points per side, 1 zone, 2 lane points and 1 jump pad.
- [ ] [manual] Running `gen_arena01.py` gives the two committed files byte for byte.
  - Command: `python3 tools/gen_arena01.py "$TMPDIR/gen"`, then `cmp` of `arena01.map` and `arena01.rules.toml` there with the committed files in `assets/maps/`.
  - Pass: exit 0.

## Results

_commands run, output summary, commit_
