# T10 Teams, spawns and rounds

Status: todo
Depends on: T09
Read: PLAN sections 1, 7, 8, 11

## Do

the remaining `MatchConfig` fields of section 8 except `characters` and `skillsOn`, the two zone counter fields, teams and sides, the four phases, the freeze, the round result rules except the zone, draws, the score, the side swap and the placement at round start, the match end, the full reset, solo mode, the match events with the `MatchPhase` event on the first tick of every round.

## Test scenarios

Folder: tests/acceptance/T10-teams-spawns-and-rounds/
Run: `ctest --preset debug -L T10-teams-spawns-and-rounds`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] one test for each rule under "Rounds" except the zone and the counts.
- [ ] [test] The round-limit order as one table: living players, total health, zone counter, draw.
- [ ] [test] After a round start every player field that exists so far has its round-start value.
- [ ] [test] The first tick of every round emits `MatchPhase`, also the first tick after `load` and with `freezeTicks` 0.
- [ ] [test] A draw gives no point and does not count toward the side swap.
- [ ] [test] Solo mode never leaves `Playing`.

## Results

_commands run, output summary, commit_
