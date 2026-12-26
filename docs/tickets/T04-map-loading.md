# T04 Map loading

Status: done
Depends on: T03
Read: PLAN sections 5, 7, 11

## Do

Valve 220 parser, brush faces, the entities and the `loadMap` errors of section 7, `tools/gen_arena01.py`, the committed `arena01.map` and `arena01.rules.toml`, the committed `boost01.map`, the shared fixture maps in `tests/support/maps/`.

## Test scenarios

Folder: tests/acceptance/T04-map-loading/
Run: `ctest --preset debug -L T04-map-loading`

The column "Today" is the state before the code. The criteria are those of the plan of this ticket.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| brush: a box gives 6 faces and 8 vertices | A1 | fails: `'map/map.h' file not found` | step 3 |
| brush: a ramp gives correct normals | A2 | fails: `'map/map.h' file not found` | step 3 |
| brush: the material of a face is the texture name of its face line | R1 | fails: `'map/map.h' file not found` | step 3 |
| broken: a broken file returns an error with the line of the fault (11 rows) | A3, worry | fails: `'map/map.h' file not found` | step 3 |
| broken: every cut of a valid map and garbage text return without a crash | A4, worry | fails: `'map/map.h' file not found` | step 3 |
| broken: a path with no file gives the File error | A5 | fails: `'map/map.h' file not found` | step 3 |
| map error: every map error of PLAN 7 with its passing neighbour (31 rows) | A6 | fails: `'map/map.h' file not found` | step 4 |
| entity: an entity of an unknown class is skipped with a log line | A7 | fails: `'map/map.h' file not found` | step 4 |
| entity: every class gives the values of its keys | R2, worry | fails: `'map/map.h' file not found` | step 4 |
| entity: spawn points and lane points keep the order of the file | R3, worry | fails: `'map/map.h' file not found` | step 4 |
| entity: the zone brush and the trigger_push brush are not solid | R4 | fails: `'map/map.h' file not found` | step 4 |
| entity: a map with only worldspawn loads | R5 | fails: `'map/map.h' file not found` | step 4 |
| maps: arena01 has 5 spawn points per side and 1 zone and 2 lane points and 1 jump pad | A8 | fails: `'map/map.h' file not found` | step 5 |
| maps: every face of arena01 has a material of PLAN 7 | R6 | fails: `'map/map.h' file not found` | step 5 |
| maps: boost01 has 2 spawn points per side and one block 96 high | R7 | fails: `'map/map.h' file not found` | step 6 |
| maps: the shared fixture maps load with a spawn point on each side | R8 | fails: `'map/map.h' file not found` | step 6 |

## Acceptance checks

- [x] [test] a box gives 6 faces and 8 vertices; a ramp gives correct normals; broken files return an error with a line number and do not crash.
  - Command: `ctest --preset debug -L T04-map-loading`.
- [x] [test] Every `loadMap` error of section 7; an entity of an unknown class is skipped.
  - Command: `ctest --preset debug -L T04-map-loading`.
- [x] [test] `arena01` has 5 spawn points per side, 1 zone, 2 lane points and 1 jump pad.
  - Command: `ctest --preset debug -L T04-map-loading`.
- [x] [manual] Running `gen_arena01.py` gives the two committed files byte for byte.
  - Command: `python3 tools/gen_arena01.py "$TMPDIR/gen"`, then `cmp` of `arena01.map` and `arena01.rules.toml` there with the committed files in `assets/maps/`.
  - Pass: exit 0.

## Results

Run on the development Mac on 2026-12-26. Windows: CI run 51955572926 on commit `0b649da`, see below.

- Tests of the ticket: `ctest --preset debug -L T04-map-loading` gave `100% tests passed out of 17`: the 16 cases above and the build check.
- All tests: `ctest --preset debug` gave `100% tests passed out of 47`, `ctest --preset release` gave `100% tests passed out of 48`. No build printed a compiler warning.
- Tests outside the locked folder: `tests/map_test.cpp` (the key rules, planes that add no face, the world limit, CRLF line ends, a folder in place of the file). Six rules were broken once each in a copy of the loader, and a test failed each time: the first equal key, the first equal `targetname`, a brush in a `spawn`, the world limit, `//` in a number value and the folder.
- `format-check` and the `lint` build: exit 0.
- Windows CI: `gh pr checks --watch`, run by the owner on 2026-12-26, gave `windows-debug pass 2m9s` and `windows-release pass 2m44s` (https://github.com/ok2ju/project-341/actions/runs/51955572926). Each job configures, builds and runs `ctest`. Claude did not read the job logs of this run. The first run, 51952771568, failed: `tests/map_test.cpp` did not compile with MSVC, which `0b649da` fixes.
- `python3 tools/gen_arena01.py "$TMPDIR/gen"` and both `cmp` commands: exit 0, no `AssertionError`. The script also failed as it must on nine changed tables: a shorter west block, a longer baffle, a route that starts off the wall, a moved zone door, the walls of the spawn rooms moved in and out, a ramp in each spawn room, a door wall that ends too early and an end wall that starts too late.
- The boxes of the generator against the tables of PLAN 7: a throwaway script read the 39 rows from `docs/PLAN.md` and found them equal. The ramps, the zone, the pad, the lane points and the spawn points were compared by eye.
- `arena01.rules.toml`: 2 spawn rooms, 4 zone doors and 22 routes, the narrowest 128 wide.
- `git diff main --stat -- docs/PLAN.md` printed nothing, so the layout keeps the mark `[draft D15]`.
- `git diff 9f8d764 -- tests/acceptance/T04-map-loading/` printed nothing. After the tests commit 3e589bd the folder changed by two approved unlocks only: 52e1bff renames one test case (decision 194), and 9f8d764 replaces a Quake class name (decision 199).
- Commit: on branch `T04-map-loading`, f3e98b8 to 0b649da.

Not verified by any command:

- That TrenchBroom opens the maps without a prompt. The header is `// Game: Generic`.
- A map file that exists but does not open, and a read that stops midway. `loadMap` returns a `File` error for both by its code (`!file` in `src/map/map.cpp`), but the tests cover only a missing file and a folder.
- The look of `arena01`. T08 draws it, and the owner looks at the layout at the T09 gate.
