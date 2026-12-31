# T50 Weapon view models

Status: todo
Depends on: T49
Read: PLAN sections 8, 10, 11

## Do

The model shader with a normal matrix, the draw of a model with no skeleton, the look row of each of the 13 weapons, the weapon models built by the export script with the nodes `muzzle` and `grip`, the placement by the muzzle point, the tint of section 10 on the model. `viewBoxes` leaves `WeaponRow`, and the box code of the weapon view leaves `render`. The locked tests that read `viewBoxes` change by the unlock steps.

Notes:

- The audit of T46 names the model of each weapon. The owner may have changed it: read the results of T46.
- The muzzle point is the one point where all box weapons end (decision 511). The tracers start there, so `effects.cpp` does not change.
- The weapon view is drawn after a depth clear, at its own field of view. This stays.
- Locked tests that read `viewBoxes` today: `tests/acceptance/T29-skill-and-character-visuals/weapon_view_test.cpp` and `looks.h`. `/core:plan` names the full list under "Invalidates".

## Do not

Do not change the muzzle point, the motion of the weapon view or the tracers. No arms and no hands.

## Test scenarios

Folder: tests/acceptance/T50-weapon-view-models/
Run: ctest --preset debug -L T50-weapon-view-models

_the test table from `/core:write-test-scenarios`_

## Acceptance checks

- [ ] [test] Every weapon row has a look row, its model loads and has the nodes `muzzle` and `grip`, and no two weapons share a model.
- [ ] [test] For every weapon the view transform puts `muzzle` on the muzzle point.
- [ ] [test] For every weapon, at 16:9 and at 4:3, no vertex is left of the screen centre or above it, and every vertex is in front of the near plane.
- [ ] [test] The normal matrix, as a table: a turn, a uniform scale and a scale that differs by axis.
- [ ] [manual] The run of T47 with both quality levels logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.
- [ ] [manual] A screenshot for the base weapon and for one weapon of each other weapon kind shows the model at the lower right.
  - Command: `build/debug/project341 --screenshot build/t50-<weapon>.png --size 1920x1080 --seed 1 --ticks 1250`, with the flags that put the weapon into the view. `plan.md` gives the final commands.
  - Pass: each picture shows the model of that weapon at the lower right, lit, with nothing of it over the crosshair.

## Results

_commands run, output summary, commit_
