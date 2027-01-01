# T55 Map materials and detail brushes

Status: todo
Depends on: T52
Read: PLAN sections 2, 7, 10, 11

## Do

The material names `clip`, `panel`, `plate`, `hazard` and `dark` of section 7 and their material rows. The texture sets of `panel`, `plate`, `hazard` and `dark` from ambientCG, with their rows in `assets/sources.toml`. The `detail` entity: the map parser, `MapData` and the world mesh. The dressing tables of `tools/gen_arena01.py` for the materials of the solid brushes and for the `detail` brushes, with the checks of the dressing rules of section 7. `tests/support/arena01_layout.map`, a copy of `arena01.map` as T52 left it. The locked test of T04 that lists the six material names changes by the unlock steps.

Notes:

- Owner answers: decisions 778 and 783. The dressing never changes a plane of a solid brush.
- Candidates of ambientCG, found through its API on 2027-01-01; nobody has looked at the images yet: `MetalPlates016A` for `panel`, `DiamondPlate008C` for `plate`, `Sign031A` (yellow and black stripes) for `hazard`, `Rubber004` or `Tiles052` for `dark`. `PaintedMetal003` is blue, `PaintedMetal004` red and `PaintedMetal008` orange: too close to a team colour.
- The results of T47 call `trim` "faint in the shade". The new sets must differ from the three grey ones in brightness or in colour.
- Expected unlock: `tests/acceptance/T04-map-loading/maps_test.cpp`, the set of six names at line 37. `plan.md` checks `tests/acceptance/T47-world-textures/material_test.cpp` too.
- `detail` brushes are for door frames, bands at the foot of a wall, stripes at the zone doors and at the edges of the ramps, panels on the long walls.

## Do not

Change a plane of a solid brush, an entity of the layout or `arena01.rules.toml`. No texture set in a team colour. No `clip` brush and no prop (T56). No texture coordinates from the `.map` file (backlog).

## Test scenarios

Folder: tests/acceptance/T55-map-materials-and-detail-brushes/
Run: ctest --preset debug -L T55-map-materials-and-detail-brushes

_the test table from `/core:write-test-scenarios`_

## Acceptance checks

- [ ] [test] Every material name of section 7 has a material row; the seven names with a texture set have three images of 1024 × 1024; `clip` and `sky` are not drawn.
- [ ] [test] A fixture map with a `detail` brush: it is not among the solid brushes, a trace passes through it, and the world mesh holds its faces with its material.
- [ ] [test] The solid brushes of `arena01` have the planes of `arena01_layout.map`, and the other entities of the layout are equal.
- [ ] [test] Every `detail` brush of `arena01` obeys the decoration rule, and the dressing maps onto itself under a half turn.
- [ ] [test] Each of the seven materials with a texture set is on a drawn face of `arena01`.
- [ ] [manual] The run of T47 with both quality levels logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.
- [ ] [manual] Screenshots of a lane, the court and the zone room show the new materials.
  - Command: `build/debug/project341 --screenshot build/t55-<n>.png --size 1920x1080 --seed <n> --ticks <ticks>`. `plan.md` gives the seeds and the ticks.
  - Pass: the pictures show what the check names.
- [ ] [manual] `python3 tools/check_assets.py` reports no problem.
  - Command: `python3 tools/check_assets.py`
  - Pass: it exits with code 0 and reports no problem.
- [ ] [manual] `ctest --preset release` passes, and under `tests/acceptance/` only the unlocked test of T04 changed.
  - Command: `ctest --preset release`, then `git diff --stat <last commit before the ticket> -- tests/acceptance/`
  - Pass: every test passes, and the diff names only what the check allows.

## Results

_commands run, output summary, commit_
