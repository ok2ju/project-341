# T47 World textures

Status: todo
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

_the test table from `/core:write-test-scenarios`_

## Acceptance checks

- [ ] [test] The image loader reads a PNG and a JPEG fixture into RGBA8 with the right size and the right corner pixels; a missing file and a broken file each give an error with a message.
- [ ] [test] Every material name of section 7 has a material row; `floor`, `wall` and `trim` have a texture set whose three images exist and are 1024 × 1024.
- [ ] [test] For a face of each of the six axis directions and for one sloped face, tangent, bitangent and normal are unit vectors at right angles, and the tangent and the bitangent point where u and v grow.
- [ ] [test] The conversion from sRGB to linear and back, as a table of values.
- [ ] [manual] `project341 --seed 1 --ticks 1250` in a debug build, once with `--quality low` and once with `--quality high`, exits with code 0 and logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.
- [ ] [manual] A screenshot of `arena01` shows the three texture sets.
  - Command: `build/debug/project341 --screenshot build/t47.png --size 1920x1080 --seed 1 --ticks 1250`
  - Pass: the floor, a wall and a trim face show their textures with no seam at a brush edge, and the pad and the zone show the grid.
- [ ] [manual] `python3 tools/check_assets.py` reports no problem.
  - Command: `python3 tools/check_assets.py`
  - Pass: exit code 0.

## Results

_commands run, output summary, commit_
