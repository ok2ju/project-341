# T05 Collision

Status: todo
Depends on: T04
Read: PLAN sections 5, 7

## Do

`traceBox`, bevel planes, grid.

## Test scenarios

Folder: tests/acceptance/T05-collision/
Run: `ctest --preset debug -L T05-collision`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] traces against a floor, wall, ramp, edge and corner.
- [ ] [test] Every row of the trace results table.
- [ ] [test] Grid and brute force give the same result for 100,000 seeded random traces.
- [ ] [manual] Average trace under 5 µs in the `timing` preset.
  - Command: `ctest --preset timing -L T05-collision -V`.
  - Pass: the average trace takes under 5 µs over the 100,000 seeded traces of the grid test.

## Results

_commands run, output summary, commit_
