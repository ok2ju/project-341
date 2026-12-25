# T11 Zone

Status: todo
Depends on: T10
Read: PLAN sections 7, 8

## Do

zone unlock, the two counters, the zone win, the `World::load` error for a map with no zone.

## Test scenarios

Folder: tests/acceptance/T11-zone/
Run: `ctest --preset debug -L T11-zone`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] a counter does not run before the unlock, with an enemy in the zone, or with nobody in the zone.
- [ ] [test] A counter keeps its value when the team leaves.
- [ ] [test] The first team to `zoneWinTicks` wins the round.
- [ ] [test] `zoneWinTicks` 0 switches the zone off.
- [ ] [test] `World::load` returns an error when the zone is on and the map has no zone.

## Results

_commands run, output summary, commit_
