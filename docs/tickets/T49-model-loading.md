# T49 Model loading

Status: done
Depends on: T46
Read: PLAN sections 2, 5, 10, 11

## Do

cgltf by `FetchContent`, pinned, and in `THIRD_PARTY.md`. `loadModel` in `render`, with no OpenGL call: meshes with positions, normals, texture coordinates and indices, the materials, the named nodes, the change to Z-up, the triangle limit and the errors of section 10. A test fixture may be a `.gltf` text file with its data inside.

Notes:

- cgltf is the new dependency that the owner approved (decision 671). Read the install text of the project first, https://github.com/jkuhlmann/cgltf, and cite it in the results. Pin the newest release tag and record it in `docs/DECISIONS.md`.
- cgltf is one header. Compile its implementation in one file of `third_party/`, with warnings off, as `stb_impl.c` does for stb.
- `loadModel` returns an error value with a message (ADR 12). It reads the image inside a model file with the image loader of T47.

## Do not

Do not read a skeleton or a clip (T51), or draw a model (T50).

## Test scenarios

Folder: tests/acceptance/T49-model-loading/
Run: ctest --preset debug -L T49-model-loading

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| model: one mesh gives its numbers as written with the axes turned to Z-up | A1, worry | does not compile: `'render/model_file.h' file not found` | step 3 |
| model: two materials keep their values and the image inside the file its pixels | A2 | same | step 4 |
| model: the nodes muzzle and grip have their full transforms in Z-up | A3, worry, the order of the meshes | same | step 4 |
| model: a mesh follows its node when the node is stretched or mirrored | R2, worry | same | step 3 |
| model: values that the file leaves out get their defaults | R3 | same | step 4 |
| model: a file with a skin and a clip loads with its mesh | R5 | same | step 4 |
| model: every model file of the game loads | A5 | same | step 4 |
| refused: a missing file and a file that is no model and a mesh with no normals | A4, worry | same | step 3 |
| refused: a model over the triangle limit but not a model at the limit | A4, R1 | same | step 3 |
| refused: a file that is broken or that points outside itself | R4, worry | same | step 4 |

"Today" is the state before the code. The criteria and the steps are those of the plan of this ticket.

Not tested: a mirrored node whose mesh has no indices, a name with a JSON escape, and a path with letters outside ASCII. `tests/model_file_test.cpp`, written after the code in the night review, holds the checks of decisions 722 to 724 that this folder does not reach. The look of a model on the screen belongs to T50.

## Acceptance checks

- [x] [test] A fixture with one mesh gives its positions, normals, texture coordinates and indices as written, turned to Z-up.
- [x] [test] A fixture with two materials gives each name, base colour and roughness, and the pixels of the image inside the file.
- [x] [test] A fixture with the nodes `muzzle` and `grip` gives both with their transforms in Z-up.
- [x] [test] Each of these is an error with a message: a missing file, a file that is no glTF, a file with no mesh, a mesh with no normals, a model over the triangle limit.
- [x] [test] Every file under `assets/models/` loads.
- [x] [manual] `THIRD_PARTY.md` lists cgltf with its licence, and `docs/DECISIONS.md` holds the pin.
  - Command: `grep -n cgltf THIRD_PARTY.md docs/DECISIONS.md third_party/CMakeLists.txt`
  - Pass: the three files name the same tag, and `THIRD_PARTY.md` holds the licence text.

## Results

Run on the development Mac on 2026-12-31, in a night run, before the commit. Windows not verified. CI not verified.

- Tests of the ticket: `ctest --preset debug -L T49-model-loading` and the same with `release` each gave `100% tests passed out of 11` (10 cases and the build test).
- All tests: `ctest --preset debug` gave `100% tests passed out of 1069`, and `ctest --preset release` gave `100% tests passed out of 1088`. No build printed a compiler warning. `format-check` and the `lint` build exit with 0.
- The locked tests: `git diff c075ae0 -- tests/acceptance/T49-model-loading/` printed nothing. No older test and no file of `tests/support/` changed.
- The dependency: cgltf `v1.15`, the newest tag of `git ls-remote --tags https://github.com/jkuhlmann/cgltf`. The install text is the section "Building" of its `README.md` at that tag, https://github.com/jkuhlmann/cgltf/blob/v1.15/README.md: "Include `cgltf.h` where you need the functionality" and "Have exactly one source file that defines `CGLTF_IMPLEMENTATION` before including `cgltf.h`". The header was read before the code used it.
- The pin: the grep of the check finds cgltf in the three files. `THIRD_PARTY.md` and decision 710 name `v1.15` on those lines. In `third_party/CMakeLists.txt` the tag is on the line `GIT_TAG v1.15` below the URL, which the grep does not print. `git diff main -- third_party/CMakeLists.txt | grep GIT_TAG` shows it as the only added pin.
- The licence text in `THIRD_PARTY.md` is equal to the file `LICENSE` of the source. The text of the JSON parser jsmn inside `cgltf.h` is there too.
- `assets/models/weapon_base.glb`: 5 meshes, 4898 triangles, 4 materials, as T46 measured. `muzzle` is at (15.9811, 0, 5.58893), the place that Blender printed in T46.
- Damaged files: a temporary program changed one to three bytes or numbers in six small test files and cut some of them short. The code before the night review read 60,000 such files with the address and undefined behaviour sanitizers and gave no error. Before that, an earlier version made cgltf read numbers at places that are not aligned. The loader now refuses such a file (decision 722). The program is not in the repository, and it did not run again after the review.
- Only `src/render/model_file.cpp` includes cgltf, and it has no OpenGL call. The game does not call `loadModel` yet: T50 does.
- `python3 tools/check_assets.py`: `check_assets: 16 files, 16 rows, no problem`, exit code 0.
- The night review added checks to the loader: numbers that are not finite, the glTF version, a limit of 1,000,000 drawn vertices, and a mesh with a skin that ignores the transform of its node. `tests/model_file_test.cpp` tests them in 4 cases. With each of 27 changes to the checks in a copy of the loader, at least one of these cases failed.
- Decisions 710 to 724 in `docs/DECISIONS.md` are night choices, owner review pending. 711, 714, 715, 717, 721, 723 and 724 propose text for PLAN 10 and ADR 13.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
