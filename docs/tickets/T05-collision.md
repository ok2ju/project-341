# T05 Collision

Status: done
Depends on: T04
Read: PLAN sections 5, 7

## Do

`traceBox`, bevel planes, grid.

## Test scenarios

Folder: tests/acceptance/T05-collision/
Run: `ctest --preset debug -L T05-collision`

The column "Today" is the state before the code. The criteria are those of the plan of this ticket.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| trace: the player box stops at a floor and a wall and a ramp and an edge and a corner (7 rows) | A1, worry | fails: `'sim/trace.h' file not found` | step 4 |
| trace: every row of the trace results table (6 cases) | A2 | fails: `'sim/trace.h' file not found` | step 4 |
| trace: the player box passes and hits a slanted edge | R1, worry | fails: `'sim/trace.h' file not found` | step 4 |
| trace: a ray stops at the floor | R2 | fails: `'sim/trace.h' file not found` | step 4 |
| trace: the stop distance is measured along the normal on a slanted approach | R3 | fails: `'sim/trace.h' file not found` | step 4 |
| trace: a box nearer than the stop distance stays where it is and can slide | R4 | fails: `'sim/trace.h' file not found` | step 4 |
| trace: the zone and a jump pad stop nothing | R5 | fails: `'sim/trace.h' file not found` | step 4 |
| trace: the lowest brush index wins between equal brushes | R7 | fails: `'sim/trace.h' file not found` | step 4 |
| trace: a map with no brush and a trace far outside the map | R8 | fails: `'sim/trace.h' file not found` | step 4 |
| grid: 100000 random traces give the same result as a test of every brush | A3, worry | fails: `'sim/trace.h' file not found` | step 4 |
| grid: a trace allocates no heap memory | R9 | fails: `'sim/trace.h' file not found` | step 4 |
| planes: every plane holds its brush and each world axis has a plane | R6 | fails: `'sim/trace.h' file not found` | step 2 |
| clearance: a box never enters a brush and never stops away from one (35,000 traces) | worry | fails: `'sim/trace.h' file not found` | step 4 |
| clearance: a player walks over a ramp and a floor seam and past a pillar corner | worry | fails: `'sim/trace.h' file not found` | step 4 |
| timing: the average trace takes under 5 microseconds | A4 `[manual]`, preset `timing` only | fails: `'sim/trace.h' file not found` | step 5 |

## Acceptance checks

- [x] [test] traces against a floor, wall, ramp, edge and corner.
  - Command: `ctest --preset debug -L T05-collision`.
- [x] [test] Every row of the trace results table.
  - Command: `ctest --preset debug -L T05-collision`.
- [x] [test] Grid and brute force give the same result for 100,000 seeded random traces.
  - Command: `ctest --preset debug -L T05-collision`.
- [x] [manual] Average trace under 5 µs in the `timing` preset.
  - Command: `ctest --preset timing -L T05-collision -V`.
  - Pass: the average trace takes under 5 µs over the 100,000 seeded traces of the grid test.

## Results

Run on the development Mac on 2026-12-26. Windows: CI run on pull request #8, see below.

- Tests of the ticket: `ctest --preset debug -L T05-collision` gave `100% tests passed out of 15`: the 14 debug cases above and the build check.
- Average trace: `ctest --preset timing -L T05-collision -V` printed `average_trace_us` 0.196, 0.195 and 0.202 in three runs. The limit is 5.
- The locked T04 tests: `ctest --preset debug -L T04-map-loading` gave `100% tests passed out of 17`.
- All tests: `ctest --preset debug` gave `100% tests passed out of 64`, `ctest --preset release` gave `100% tests passed out of 65`. No build printed a compiler warning.
- Tests outside the locked folder: `tests/trace_test.cpp` (a map at the world limit, and 4200 large brushes that overlap, decision 204). With the loader from before the fix of review round 1, the second one ends in an AddressSanitizer `heap-buffer-overflow`.
- `format-check` and the `lint` build: exit 0.
- Windows CI: the owner reported on 2026-12-26 that the pipelines of pull request #8 are green (https://github.com/ok2ju/project-341/pull/8). `.github/workflows/windows.yml` configures, builds and runs `ctest` for `debug` and `release`. Claude did not see the run or its logs.
- `git diff 81b8ce4 -- tests/acceptance/T05-collision/` printed nothing.
- Commit: d638c22 on branch `T05-collision`, merged to `main` as 7e99f2b (#8).

Not verified by any command:

- That `traceBox` uses the grid. The result is the same without it, so only a review of `src/sim/trace.cpp` shows it.
