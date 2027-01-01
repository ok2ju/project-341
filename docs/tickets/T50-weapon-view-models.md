# T50 Weapon view models

Status: done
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

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| weapon looks: every weapon has its own model with a muzzle and a grip | A1, worry | does not compile: `'render/looks.h' file not found` | step 3 |
| weapon view: the muzzle of every weapon is on the muzzle point | A2, worry | same | step 3 |
| weapon view: no vertex is left of the screen centre or above it or in front of the near plane | A3, worry | same | step 3 |
| weapon view: every gun points forward and stands upright and is not mirrored | R1, worry | same | step 3 |
| weapon view: the front end of every gun is at the muzzle point and its middle is on the screen | R2 | same | step 3 |
| normal matrix: a turned normal stands on the turned surface and looks out of its outer side | A4, worry | same | step 3 |
| weapon view: the surface of every gun has its front and its normals on the outer side | worry | same | step 3 |
| weapon view: the tracer of a shot starts at the muzzle point of the camera | R3, worry | same | step 1, then a guard |
| weapon in view: it is the weapon in hand and during a switch the old one and none for a dead or inactive player | R4, worry | same | step 3 |
| weapon colour: a running tint mixes into it in sRGB and nothing else changes it | R5, worry | same | step 3 |
| loadWeaponModels: the folder of the game gives the model of each look row by weapon ID | R6, worry | same | step 3 |
| loadWeaponModels: one missing or broken file or one without a muzzle or a grip refuses all | R6 | same | step 3 |

"Today" is the state before the code. The criteria and the steps are those of the plan of this ticket.

Not tested: a tint on another player (`weaponColor` gets one player only), that a file holds the gun of its weapon and not that of another one, the size of a gun on the screen, and the draw itself. The pictures and the window runs of the results cover the last three. One more window run covers a material with a base colour image.

## Acceptance checks

- [x] [test] Every weapon row has a look row, its model loads and has the nodes `muzzle` and `grip`, and no two weapons share a model.
- [x] [test] For every weapon the view transform puts `muzzle` on the muzzle point.
- [x] [test] For every weapon, at 16:9 and at 4:3, no vertex is left of the screen centre or above it, and every vertex is in front of the near plane.
- [x] [test] The normal matrix, as a table: a turn, a uniform scale and a scale that differs by axis.
- [x] [manual] The run of T47 with both quality levels logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.
- [x] [manual] A screenshot for the base weapon and for one weapon of each other weapon kind shows the model at the lower right.
  - Command: `build/debug/project341 --screenshot build/t50-<weapon>.png --size 1920x1080 --seed 1 --ticks 1250`, with the flags that put the weapon into the view. `plan.md` gives the final commands.
  - Final commands: no such flag exists. The run `build/debug/project341 --screenshot build/t50.png --size 1920x1080 --seed 1 --ticks 1250` with temporary code saved a picture of each weapon (see Results). The final code: `build/debug/project341 --screenshot build/t50-weapon_base-final.png --size 1920x1080 --seed 1 --ticks 1250`.
  - Pass: each picture shows the model of that weapon at the lower right, lit, with nothing of it over the crosshair.

## Results

Run on the development Mac on 2027-01-01, in a night run, before the commit. Windows not verified. CI not verified.

- Tests of the ticket: `ctest --preset debug -L T50-weapon-view-models` and the same with `release`: all 13 tests pass (12 cases and the build test).
- All tests: `ctest --preset debug`: all 1082 pass. `ctest --preset release`: all 1101 pass. `format-check` and the `lint` build exit with 0.
- The locked tests: `git diff bdbc1b2 -- tests/acceptance/T50-weapon-view-models/` printed nothing.
- Unlocked folders of older tickets: T14 (commit 50eede9, decision 737) and T29 (commit d0ad2b4, decision 738). Both changed before the code existed.
- The pictures of all 13 weapons: no flag puts a given weapon into the view, so temporary code in `runScreenshot` saved `build/t50-<weapon>.png` for each weapon, `build/t50-none.png` with no weapon and `build/t50-tint.png` with a tint, in the run `build/debug/project341 --screenshot build/t50.png --size 1920x1080 --seed 1 --ticks 1250` (exit code 0, no `GL error`). The code is gone: `git diff main -- src/app/app.cpp` prints nothing.
- The place of the models: a script compared each picture with `build/t50-none.png`. Every pixel that differs has a column of 1087 or more and a row of 620 or more, so nothing is over the crosshair at (960, 540). The smallest gun, the hand cannon, covers 59,276 pixels and the largest, the launcher, 155,274.
- The look of the models: Claude looked at the 13 pictures. Each gun is upright, its barrel points away from the viewer, it has no hole, and its upper faces are lighter than its sides.
- The tint (1.0, 0.85, 0.25) moves the mean colour of the base weapon from (63, 60, 57) to (111, 97, 51).
- The boxes are gone: a grep for `viewBoxes`, `WeaponView`, `weaponView(`, `kMaxWeaponViewParts` and `kWeaponColor` in `src` and `tests` finds nothing. In `effects.cpp` and `world.frag` only comments changed, and `lighting.h` did not change. `drawShadowMap` does not draw the weapon.
- The model files: all 13 rows exported again gave the same 13 checksums, and `--check` of each file exits with 0. `python3 tools/check_assets.py`: `check_assets: 28 files, 28 rows, no problem`.
- Both quality levels, final code: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`: exit code 0 twice, 1250 ticks, no line with `GL error`.
- The final code, base weapon: `build/debug/project341 --screenshot build/t50-weapon_base-final.png --size 1920x1080 --seed 1 --ticks 1250`: the picture is saved and the log has no `GL error` line. The exit code of this run was not kept. The gun is at the lower right, and nothing of it is over the crosshair. No HUD part overlaps the gun there.
- The HUD over the gun, final code: `build/debug/project341 --screenshot build/t50-weapon_base-hud.png --size 1920x1080 --seed 1 --rounds 1 --ticks 7200`: exit code 0, no `GL error`. The scoreboard of the match end darkens the part of the gun behind it, and its text is complete over the gun.
- The start logs `weapon models: count=13 triangles=42681`.
- The base colour image of a material: no gun of the pack has one, so the 13 pictures do not draw the upload in `Renderer::addWeapon`. A test panel took the place of `weapon_base.glb` in `build/debug` only, for one run: `build/debug/project341 --screenshot build/t50-textured.png --size 1920x1080 --seed 1 --ticks 1250`, exit code 0, no `GL error`. One half of the panel has an image of 8 colours, 80 x 24 pixels, and the other half has the same colours as base colours with no image. The centres of all 8 cells have equal pixels in both halves, so the image is upright, not mirrored and read as sRGB. The build then restored the real model (`cmp` exits with 0).
- The field of view, by reading the code: `Renderer::draw` gives `drawWeapon` the constant `kDefaultHorizontalFov` and not the field of view of the frame, so a zoom does not change the size of the gun (PLAN 10). No test and no picture covers it.
- Decision 725 is an owner answer. Decisions 726 to 738 are night choices, owner review pending. 727, 732, 733, 734 and 735 propose text for PLAN 10 and ADR 13. Decision 739 follows from the Do and replaces the decisions 510 and 524 for the weapons.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
