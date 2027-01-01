# T60 Skill images

Status: todo
Depends on: T52
Read: PLAN sections 10, 11, 14

## Do

`tools/gen_skill_images.py` with one row of shapes for each of the 36 skills, and `assets/icons/skills.png`, committed. The cooldown icons of the HUD and the rows of the draft screen draw the cell of each skill. The glyphs of the three categories leave `ui`. A locked test that reads those glyphs changes by the unlock steps.

Notes:

- Owner answers: decisions 781 and 784. 12 characters with 3 skills each are 36 images.
- Today: three glyphs of flat quads in `src/ui/hud.cpp` (lines 150 to 184, drawn at 480 to 517), and rows of text on the draft screen (`src/app/menu.cpp`, lines 306 to 330).
- The shapes of a row say what the skill does: its delivery and its effect (PLAN 14). `gen_skill_images.py` follows `tools/gen_sounds.py`: data rows, the standard library, a committed result. `tools/gen_icon.py` writes the icon of the game and already has distance functions, edge smoothing and a PNG writer: use them, do not write them again.
- The test folders of T15, T26, T29 and T38 read the HUD or the draft screen. `plan.md` names those that read the glyphs.

## Do not

Take a picture from another source. No code for one skill. No change of the menu state model. No Python package.

## Test scenarios

Folder: tests/acceptance/T60-skill-images/
Run: ctest --preset debug -L T60-skill-images

_the test table from `/core:write-test-scenarios`_

## Acceptance checks

- [ ] [test] The image is 1536 × 1536 and loads.
- [ ] [test] Every skill row has a cell; its shape covers between 8 % and 60 % **[tune]** of the cell and leaves 12 pixels **[tune]** free on every side.
- [ ] [test] Any two cells differ in at least 5 % **[tune]** of their pixels.
- [ ] [test] The HUD draws the cell of each of the three skills of the player in view, in the colour of the skill.
- [ ] [test] On the draft screen, at 16:9 and at 4:3, the three images of each character lie inside its row and cover no text.
- [ ] [manual] `python3 tools/gen_skill_images.py --check` reports that the committed image equals its output.
  - Command: `python3 tools/gen_skill_images.py --check`
  - Pass: it exits with code 0.
- [ ] [manual] Screenshots of the HUD and of the draft screen show the images.
  - Command: `build/debug/project341 --screenshot build/t60-<n>.png --size 1920x1080 --seed <n> --ticks <ticks>`. `plan.md` gives the seeds and the ticks.
  - Pass: the pictures show what the check names.
- [ ] [manual] The run of T47 with both quality levels logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.

## Results

_commands run, output summary, commit_
