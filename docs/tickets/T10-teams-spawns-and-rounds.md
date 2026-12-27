# T10 Teams, spawns and rounds

Status: done
Depends on: T09
Read: PLAN sections 1, 7, 8, 11

## Do

the remaining `MatchConfig` fields of section 8 except `characters` and `skillsOn`, the two zone counter fields, teams and sides, the four phases, the freeze, the round result rules except the zone, draws, the score, the side swap and the placement at round start, the match end, the full reset, solo mode, the match events with the `MatchPhase` event on the first tick of every round.

## Test scenarios

Folder: tests/acceptance/T10-teams-spawns-and-rounds/
Run: `ctest --preset debug -L T10-teams-spawns-and-rounds`

The column "Today" is the state before the code. The criteria are those of the plan of this ticket.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| load: the neutral config has no freeze and no zone win and no round limit | R1 | fails: no `freezeTicks` | step 1 |
| load: the match starts in Freeze with an empty score and team A on side 0 (table: neutral, teamSize 2 + F 3, solo, W 1) | A1 P1, Interface "after load" | fails: no `phase` | step 3 |
| phase: Freeze covers exactly freezeTicks ticks (table: F 3, 1, 0) | A1 P4, worry 1 | fails: no `freezeTicks` | step 4 |
| phase: a player in Freeze turns its view and does not move or crouch or jump | A1 P5 | fails: no `freezeTicks` | step 4 |
| phase: roundTimer is 1 on the first Playing tick and does not grow in RoundEnd | A1 P6 | fails: no `roundTimer` | step 5 |
| phase: RoundEnd covers the result tick and exactly roundEndTicks more ticks | A1 P10, worry 1 | fails: no `roundEndTicks` | step 5 |
| phase: the match ends when a team has roundsToWin points and MatchEnd changes nothing | A1 P11, worry 7 | fails: no `roundsToWin` | step 5 |
| result: a tick that ends with no living player on both teams is a draw | A1 P7 | fails: no `lastResult` | step 5 |
| result: a team with no living player loses the round and the other team gets a point (table: 4 rows) | A1 P8 | fails: no `lastResult` | step 5 |
| result: a tick in Freeze or in RoundEnd decides nothing (2 subcases) | A1 P9, worry 2 | fails: no `roundsWon` | step 5 |
| result: at the round limit more living players win and then more health and then the zone (table: 5 rows × both teams) | A2, worry 2 | fails: no `roundLimitTicks` | step 5 |
| result: the round limit decides on the tick that brings roundTimer to roundLimitTicks (roundTimer 3; L 0) | A2 "Also" | fails: no `roundLimitTicks` | step 5 |
| result: a draw gives no point and does not count for the side swap (W 2 with a draw before and after the swap; W 1) | A5, worry 3 | fails: no `sideOfTeamA` | step 5 |
| round start: the sides swap once after the point that makes the score sum roundsToWin - 1 | A1 P2, worry 4 | fails: no `sideOfTeamA` | step 5 |
| round start: each active player stands on the spawn point of its team's side (table: before, after the swap) | A1 P3 | fails: no `sideOfTeamA` | step 5 |
| round start: a dead player stays dead in RoundEnd and lives again in the next round | A1 P12 | fails: no `roundEndTicks` | step 5 |
| round start: the round fields and the player fields are reset and the score is kept | A3, worry 5 | fails: no `health` | step 5 |
| event: a phase change and the first tick of a round emit exactly one MatchPhase (table: F 3, F 0) | A4, worry 6 | fails: no `EventType::MatchPhase` | step 5 |
| event: with solo the world plays from the first tick and never decides a result | A6, worry 8 | fails: no `phase` | step 5 |
| memory: no tick of a whole match allocates | R3 | fails: no `phase` | step 5 |
| memory: a restored state goes on exactly as the run that it came from (table: 5 copy points) | R4 | fails: no `phase` | step 5 |
| load: a second load after two points and the swap gives the state of a fresh world | R5 | fails: no `roundsWon` | step 5 |
| load: Match::start copies roundsToWin of the options into the config | R6 | fails: no `roundsToWin` | step 6 |

Not tested:
- R2: `[manual]`, the `grep` of `plan.md`.
- R7: the locked tests of T05, T06, T07, T08 and T44, run by their own labels.

## Acceptance checks

- [x] [test] one test for each rule under "Rounds" except the zone and the counts.
  - Command: `ctest --preset debug -L T10-teams-spawns-and-rounds`.
- [x] [test] The round-limit order as one table: living players, total health, zone counter, draw.
  - Command: `ctest --preset debug -L T10-teams-spawns-and-rounds`.
- [x] [test] After a round start every player field that exists so far has its round-start value.
  - Command: `ctest --preset debug -L T10-teams-spawns-and-rounds`.
- [x] [test] The first tick of every round emits `MatchPhase`, also the first tick after `load` and with `freezeTicks` 0.
  - Command: `ctest --preset debug -L T10-teams-spawns-and-rounds`.
- [x] [test] A draw gives no point and does not count toward the side swap.
  - Command: `ctest --preset debug -L T10-teams-spawns-and-rounds`.
- [x] [test] Solo mode never leaves `Playing`.
  - Command: `ctest --preset debug -L T10-teams-spawns-and-rounds`.

## Results

Run on the development Mac on 2026-12-27, before the commit of the code. Windows: CI run on pull request #20, see below.

- Tests of the ticket: `ctest --preset debug -L T10-teams-spawns-and-rounds` gave `100% tests passed out of 24`: 23 test cases and the build of the program.
- With only the interface declared, `ctest --preset debug` failed in 22 of 184 tests. All 22 are tests of this ticket. The 23rd case, the neutral config, was green from then on, as `tests.md` expects.
- All tests: `ctest --preset debug` gave `100% tests passed out of 186`, `ctest --preset release` gave `100% tests passed out of 191`. No build printed a compiler warning.
- Tests outside the locked folder: `tests/world_test.cpp` has two cases, written after review round 1. Two dead teams draw also with unequal zone counters, and solo has no round timer. With both rules removed from `src/sim/world.cpp`, these two cases failed and every other test passed.
- The locked tests in debug and release, each `100% tests passed`: T05 out of 15 and 15, T06 out of 33 and 34, T07 out of 16 and 17, T08 out of 16 and 16, T44 out of 6 and 8.
- Defaults: the `grep` of the seven fields in `src/sim/match_config.h` printed 7, 1, 375, 3750, 1250, 11250 and 375, with `[tune]` on the five tick fields.
- `format-check` and the `lint` build: exit 0.
- Unlocks: T06 in commit e072bd2 and T08 in commit c34bf59 (decisions 243 and 244).
- `tests/support/neutral_config.h` has three new neutral values: `freezeTicks`, `zoneWinTicks` and `roundLimitTicks` are 0.
- `git diff 8d26273 -- tests/acceptance/T10-teams-spawns-and-rounds/` printed nothing.
- Until T12 nobody dies in the game, so each round ends as a draw at the limit of 90 s.
- Windows CI: the owner reported on 2026-12-27 that all checks of pull request #20 are green (https://github.com/ok2ju/project-341/pull/20). Its last commit is cdfa307. Claude did not read the run, because `gh` failed in its sandbox.
- Commit: cdfa307 on branch `T10-teams-spawns-and-rounds`, merged to `main` as af5fe9a (#20).
