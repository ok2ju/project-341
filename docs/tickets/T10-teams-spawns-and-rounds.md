# T10 Teams, spawns and rounds

Status: todo
Depends on: T09
Read: PLAN sections 1, 7, 8, 11

## Do

the `MatchConfig` fields of section 8, teams and sides, the four phases, the freeze, the round result rules except the zone, draws, the score, the side swap, the match end, the full reset, solo mode, the kill and death counts, the match events.

## Test scenarios

Folder: tests/acceptance/T10-teams-spawns-and-rounds/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] one test for each rule under "Rounds" except the zone.
- [ ] [test] The round-limit order as one table: living players, total health, zone counter, draw.
- [ ] [test] After a round start every player field has its round-start value.
- [ ] [test] A draw gives no point and does not count toward the side swap.
- [ ] [test] Solo mode never leaves `Playing`.

## Results

_commands run, output summary, commit_
