# T49 Model loading

Status: todo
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

_the test table from `/core:write-test-scenarios`_

## Acceptance checks

- [ ] [test] A fixture with one mesh gives its positions, normals, texture coordinates and indices as written, turned to Z-up.
- [ ] [test] A fixture with two materials gives each name, base colour and roughness, and the pixels of the image inside the file.
- [ ] [test] A fixture with the nodes `muzzle` and `grip` gives both with their transforms in Z-up.
- [ ] [test] Each of these is an error with a message: a missing file, a file that is no glTF, a file with no mesh, a mesh with no normals, a model over the triangle limit.
- [ ] [test] Every file under `assets/models/` loads.
- [ ] [manual] `THIRD_PARTY.md` lists cgltf with its licence, and `docs/DECISIONS.md` holds the pin.
  - Command: `grep -n cgltf THIRD_PARTY.md docs/DECISIONS.md third_party/CMakeLists.txt`
  - Pass: the three files name the same tag, and `THIRD_PARTY.md` holds the licence text.

## Results

_commands run, output summary, commit_
