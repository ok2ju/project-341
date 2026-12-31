# T47 World textures

Status: done
Depends on: T46
Read: PLAN sections 2, 7, 10, 11

## Do

`stb_image` in `stb_impl.c` and the image loader of `render`. The material rows. The texture sets of `floor`, `wall` and `trim` from ambientCG or Poly Haven, with their rows in `assets/sources.toml`. Tangent and bitangent of a face. The normal image, the specular term and the linear light of section 10 in the world shader. Mipmaps and filtering. First values of the sun and ambient constants for linear light.

Notes:

- `stb_image.h` is in the stb commit that T01 pinned (decision 671). `THIRD_PARTY.md` names it in the row of stb.
- Both sources offer every texture at 1024 × 1024 with a normal image in the OpenGL form. Take clean surfaces with little noise: painted metal, panels, smooth concrete. They must fit the stylised models (decision 669).
- The world shader uses `mat3(model)` for normals today. The world has no model matrix that scales, so this ticket does not change it; T50 adds the normal matrix for models.
- The sun and ambient constants were set for light in sRGB space (T39, T43). Set them again so that `arena01` is about as bright as before. T54 tunes them.
- `/core:plan` names the locked tests that change under "Invalidates". Look at `tests/acceptance/T08-world-rendering-and-camera/mesh_test.cpp` first: it reads the grid texels and the number of materials.

## Do not

Do not change the `.map` files, the map parser or the material names.

## Test scenarios

Folder: tests/acceptance/T47-world-textures/
Run: ctest --preset debug -L T47-world-textures

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| image: a PNG gives its exact RGBA texels with the top row first | A1, worry | does not compile: `'render/image.h' file not found` | step 3 |
| image: a JPEG gives its four corner colours with the top row first | A1, worry | same | step 3 |
| image: a PNG with one channel gives the grey in red and green and blue | R1, worry | same | step 3 |
| image: a missing file and a broken file give an error with the path and no image | A1, worry | same | step 3 |
| image: the bytes of a file decode to the same image as the file | R1 | same | step 3 |
| image: flipRows turns the order of the rows around and keeps each row | R2, worry | same | step 3 |
| color: sRGB to linear and back follows the table | A4 | does not compile: `'render/color.h' file not found` | step 3 |
| materials: each name has one row and pad and zone and sky have no texture set | A2, R3 | does not compile: `'render/image.h' file not found` | step 4 |
| materials: the three images of floor and wall and trim load and are 1024 x 1024 | A2 | same | step 4 |
| axes: the six faces of a box have the projection axes as tangent and bitangent | A3, worry | does not compile: `no member named 'tangent' in 'p341::WorldVertex'` | step 5 |
| axes: a slope has its tangent and its bitangent in the face along u and v | A3, worry | same | step 5 |
| axes: uv is the place along the projection axes divided by the repeat size | R3 | same, then `unknown type name 'MaterialRow'` | step 5 |

"Today" is the state before the code. The criteria and the steps are those of the plan of this ticket. The unlock of decision 699 took the commas out of four names.

Not tested: the flip of the rows at the upload, the normal image and the sRGB conversion in the shader. They need OpenGL, so only the pictures cover them.

## Acceptance checks

- [x] [test] The image loader reads a PNG and a JPEG fixture into RGBA8 with the right size and the right corner pixels; a missing file and a broken file each give an error with a message.
- [x] [test] Every material name of section 7 has a material row; `floor`, `wall` and `trim` have a texture set whose three images exist and are 1024 × 1024.
- [x] [test] For a face of each of the six axis directions and for one sloped face, tangent, bitangent and normal are unit vectors at right angles, and the tangent and the bitangent point where u and v grow.
- [x] [test] The conversion from sRGB to linear and back, as a table of values.
- [x] [manual] `project341 --seed 1 --ticks 1250` in a debug build, once with `--quality low` and once with `--quality high`, exits with code 0 and logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.
- [x] [manual] A screenshot of `arena01` shows the three texture sets.
  - Command: `build/debug/project341 --screenshot build/t47.png --size 1920x1080 --seed 1 --ticks 1250`
  - Pass: the floor, a wall and a trim face show their textures with no seam at a brush edge, and the pad and the zone show the grid.
- [x] [manual] `python3 tools/check_assets.py` reports no problem.
  - Command: `python3 tools/check_assets.py`
  - Pass: exit code 0.

## Results

Run on the development Mac on 2026-12-31, in a night run, before the commit. Windows not verified. CI not verified.

- Tests of the ticket: `ctest --preset debug -L T47-world-textures` and the same with `release` each gave `100% tests passed out of 13` (12 cases and the build test).
- All tests: `ctest --preset debug` gave `100% tests passed out of 1047`, and `ctest --preset release` gave `100% tests passed out of 1066`. No build printed a compiler warning. `format-check` and the `lint` build exit with 0.
- The locked tests: `git diff 65c7467 -- tests/acceptance/T47-world-textures/` printed nothing. The first commit of the tests is 03021a0. Commit 65c7467 is the unlock of decision 699 and changes four test names only. No older test and no file of `tests/support/` changed.
- Window runs, `--seed 1 --ticks 1250` in debug with `--quality low` and with `--quality high`: exit code 0 twice, no line with `GL error`. Both logs hold `textures: sets=3 anisotropy=8`. `tools/night.py` ran them again after the shader fix of the code review (decision 692), so they hold for the final code.
- Screenshot: the ticket command gave exit code 0. It shows the west spawn room only, so temporary cameras took six more views (decision 698). Read from these pictures: floor, wall and trim show their textures, no seam shows at a brush edge, and the pad and the zone show the grid. The texture of `trim` is faint in the shade. It shows clearly only in a brightened crop. The six views are from before the shader fix of the code review. The ticket picture was taken again after it: 6 pixels are darker than in the old one, by up to 3 of 255.
- Row order and bump direction: `orientation.py` fits the wall of the ticket picture to the albedo and the normal image, on both sides of the door. The order that the code means gives R² 0.977. The three mirrored orders give 0.783 or less, and no texture at all gives 0.767 or less. The bumps are bright on the side of the nearest lamp: the tangent term is -0.48 at y > 0 and +0.52 at y < 0, the bitangent term is +0.32 on both sides. This covers one wall that looks to -X. The other directions rest on the `axes` tests.
- The shader fix of the code review: a face that looks away from a light gets no light from it. Pictures with the old and the new shader, 8 cameras at each quality level: no pixel is brighter. At low quality 7 of the 8 views have darker pixels (5 to 13233 for each view, by up to 68 of 255), at high quality 4 of 8 (11 to 13762, by up to 23). The temporary cameras saved only the lower left 1280 × 720 of each picture, so the rest of these views was not compared.
- Brightness, the mean of all sRGB channel values before and after. The first row holds for the final code. The other six are from before the shader fix, which can only make a view darker:

| View | Before | After | Change |
| --- | --- | --- | --- |
| ticket command | 90.7 | 87.7 | -3.3 % |
| north lane | 69.4 | 69.6 | +0.2 % |
| zone room | 95.9 | 91.6 | -4.5 % |
| jump pad | 59.1 | 57.9 | -2.1 % |
| wall corner | 90.5 | 85.7 | -5.3 % |
| view of bot 1 | 122.2 | 112.2 | -8.2 % |
| view of bot 5 | 79.8 | 82.3 | +3.1 % |

- `python3 tools/check_assets.py`: `check_assets: 10 files, 10 rows, no problem`, exit code 0. `--self-test` exits with 0.
- A missing image: with `Concrete016/normal.png` moved away, the game logged `[error] the image file does not open: .../Concrete016/normal.png` and gave exit code 1. This run used a release build that skipped the message box. The file is back and the skip is gone.
- Not changed against `main`: the shaders of the lines, the quads and the shadow map, the maps, the map parser and the pinned commit of stb. No temporary code is left.
- Decisions 688 to 699 in `docs/DECISIONS.md`. 688 is an owner answer. 689 to 699 are night choices, owner review pending. The owner judges the look at T54.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
