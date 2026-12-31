# T48 Sky

Status: done
Depends on: T47
Read: PLAN sections 7, 10

## Do

One sky image of Poly Haven with its rows in `assets/sources.toml`, the script of `tools/blender/` that writes the six faces, the cube map, the sky drawn behind the world.

Notes:

- A `sky` face of the map is still not drawn (section 7). The sky shows wherever no face is drawn.
- Take a sky image with a clear sun, so that the shadows of the map agree with it. The script turns the image until its sun lies in the sun direction of `render`, and writes the faces as 8-bit images.
- The sky does not light the scene. T54 tunes the sun and ambient constants against it.

## Test scenarios

Folder: tests/acceptance/T48-sky/
Run: ctest --preset debug -L T48-sky

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| sky images: the six files exist and are 1024 x 1024 | A1, worry | does not compile: `'render/sky.h' file not found` | step 2 |
| sky images: the brightest part lies in the sun direction | A2, worry | same | step 2 |
| sky images: the colours go on over each of the 12 edges of the cube | R1, worry | same | step 2 |
| loadSky: each face of the game is the image of the file with the same index | R2, worry | same | step 3 |
| loadSky: one missing or broken or wrongly sized image refuses the sky | R3, worry | same | step 3 |
| loadSky: a folder that does not exist is an error with the path of the first image | R3 | same | step 3 |

"Today" is the state before the code. The criteria and the steps are those of the plan of this ticket.

Not tested: the upload of the faces, the lookup in the shader and the draw order. They need OpenGL, so only the pictures cover them. A sky that is mirrored through its sun also passes all six tests. Only a comparison with the source image can show that.

## Acceptance checks

- [x] [test] The six images exist and are 1024 × 1024.
- [x] [test] The brightest part of the cube map lies within 10 degrees of the sun direction of `render`.
- [x] [manual] The run of T47 with both quality levels logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.
- [x] [manual] A screenshot of `arena01` shows the sky above the walls.
  - Command: `build/debug/project341 --screenshot build/t48.png --size 1920x1080 --seed 1 --ticks 1250`
  - Pass: the sky fills every part of the picture where no face is drawn, with no seam between two faces of the cube.
  - Passed with the pictures of temporary cameras, not with the picture of this command, which shows no sky. See "Screenshot" in the results.

## Results

Run on the development Mac on 2026-12-31, in a night run, before the commit. Windows not verified. CI not verified.

- Tests of the ticket: `ctest --preset debug -L T48-sky` and the same with `release` each gave `100% tests passed out of 7` (6 cases and the build test).
- All tests: `ctest --preset debug` gave `100% tests passed out of 1054`, and `ctest --preset release` gave `100% tests passed out of 1073`. No build printed a compiler warning. `format-check` and the `lint` build exit with 0.
- The locked tests: `git diff 9ee6c01 -- tests/acceptance/T48-sky/` printed nothing. No older test and no file of `tests/support/` changed.
- Window runs, `--seed 1 --ticks 1250` in debug with `--quality low` and with `--quality high`: exit code 0 twice, no line with `GL error`. Both logs hold `sky: faces=6 size=1024`.
- Screenshot: the ticket command gave exit code 0 and no line with `GL error`. Its view is the west spawn room, where walls and floor cover every pixel, so **this picture shows no sky**. The check rests on the pictures of temporary cameras (decision 709): eight views at each quality level, one of them the view of the ticket command. The command was `build/release/project341 --screenshot build/t48-temp.png --size 1920x1080 --seed 1 --ticks 1250`, with exit code 0. It wrote `build/t48-temp-<low or high>-<view>.png` with the views `main`, `yaw0`, `yaw90`, `yaw180`, `yaw270`, `sun`, `up` and `zone`. The release build had temporary code for the cameras and for a magenta clear colour, so the command does not give these pictures again. That code is gone, and the files of the sky did not change after it.
- Read from the 16 pictures: no pixel has the clear colour, so the sky fills every place with no face. The four raised views, the view at the sun and the view straight up show the sky above the walls. No line shows at an edge of the cube.
- Direction: in the view straight at `kSunDirection`, the middle of the white pixels is 17.4 pixels from the centre of the picture. The limit of 10 degrees is 142 pixels at this size.
- Quality: the sky is equal at both levels. The view at the sun is equal in every pixel, and the view straight up differs only where the weapon is.
- The script: `build_sky: sun height 60.4 degrees, 1.4 degrees from the sun direction`. A second run wrote the same six files.
- `python3 tools/check_assets.py`: `check_assets: 16 files, 16 rows, no problem`, exit code 0. `--self-test` exits with 0.
- A missing image: with `nz.png` moved away, the game logged `[error] the image file does not open: .../assets/sky/nz.png` and gave exit code 1. This run used a debug build that skipped the message box. The file is back and the skip is gone.
- Not changed against `main`: the sun and ambient constants, the world shaders, the world mesh, the material table, the maps and the map parser. No temporary code is left.
- Not checked: how the HUD reads over the bright sky. The pictures of the temporary cameras have no HUD. The owner can see it at T54.
- Decisions 700 to 709 in `docs/DECISIONS.md`. 700 is an owner answer. 701 to 709 are night choices, owner review pending. The owner judges the look at T54.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
