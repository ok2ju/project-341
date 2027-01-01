# T56 Map props

Status: todo
Depends on: T55
Read: PLAN sections 2, 7, 10, 11

## Do

Download the pack "Modular Sci-Fi MegaKit" of Quaternius into `art/`, with no account. The audit, written into the ticket: the models taken, with their size, their triangles and their image. The prop models, built by the export script into `assets/models/props/`, with one shared image file for a trim sheet. The `prop` entity: the map parser with its errors, and `MapData`. The draw of the props with the model shader, and their shadow at high quality. The material `clip` in the dressing table: the four crates of the outer lanes, and each other brush that gets a prop. The props of the dressing table, with the checks of the dressing rules.

Notes:

- Owner answers: decisions 778 and 783. A prop has no collision; a `clip` brush under it keeps the collision of the layout.
- The pack, checked in its files on 2027-01-01: https://quaternius.com/packs/modularscifimegakit.html, CC0 by `License_Standard.txt`, a download from itch.io with no login, glTF. 190 models: 84 walls, 38 platforms, 28 props, 29 decals, 8 columns. Its textures are trim sheets with emissive maps; the emissive maps are not used.
- `art/essentials-kit/` is already there and has crates, barrels and lockers.
- The scale of an export row fits a prop to its brush. A wall part that is deeper than 12 units gets a smaller depth or leaves.

## Do not

Give a prop a collision, or read a prop in `sim` or `bots`. No emissive image and no normal image. No pack of another source. Stop and ask the owner when the pack needs an account.

## Test scenarios

Folder: tests/acceptance/T56-map-props/
Run: ctest --preset debug -L T56-map-props

_the test table from `/core:write-test-scenarios`_

## Acceptance checks

- [ ] [test] A fixture map with two `prop` entities gives their origin, angle and model in file order; each of these is an error with a message: more than 256 props, an angle that is no multiple of 90, a prop with no `model`.
- [ ] [test] The model matrix of a prop, as a table of the four angles.
- [ ] [test] A `clip` face blocks a trace and is not in the world mesh.
- [ ] [test] Every prop of `arena01` names a model that loads, and two props that name one image file load it once.
- [ ] [test] Every `clip` brush of `arena01` has exactly one prop, within 4 units on every side; every other prop obeys the decoration rule; the dressing maps onto itself under a half turn.
- [ ] [test] The four crates of the outer lanes are `clip` brushes.
- [ ] [test] The solid brushes of `arena01` have the planes of `arena01_layout.map`.
- [ ] [manual] The run of T47 with both quality levels logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.
- [ ] [manual] Screenshots of a lane, the court and the zone room show the props, with their shadows at high quality.
  - Command: `build/debug/project341 --screenshot build/t56-<n>.png --size 1920x1080 --seed <n> --ticks <ticks>`. `plan.md` gives the seeds and the ticks.
  - Pass: the pictures show what the check names.
- [ ] [manual] `python3 tools/check_assets.py` reports no problem.
  - Command: `python3 tools/check_assets.py`
  - Pass: it exits with code 0 and reports no problem.
- [ ] [manual] `ctest --preset release` passes, and no test of an older ticket changed.
  - Command: `ctest --preset release`, then `git diff --stat <last commit before the ticket> -- tests/acceptance/`
  - Pass: every test passes, and the diff names only what the check allows.

## Results

_commands run, output summary, commit_
