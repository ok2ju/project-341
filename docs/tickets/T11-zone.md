# T11 Zone

Status: done
Depends on: T10
Read: PLAN sections 7, 8

## Do

zone unlock, the two counters, the zone win, the `World::load` error for a map with no zone.

## Test scenarios

Folder: tests/acceptance/T11-zone/
Run: `ctest --preset debug -L T11-zone`

The column "Today" is the state with the interface declared and no zone code. The criteria are those of the plan of this ticket.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| counter: it does not run before the unlock or with an enemy or with nobody in the zone (table: 3 rows + 2 control rows) | A1, worries 1 and 2 | fails: `counter_test.cpp:59` `{0, 0} == {1, 0}`, the two control rows only | step 4 |
| counter: it keeps its value when the team leaves the zone (5 steps) | A2, worry 3 | fails: `counter_test.cpp:97` `zoneHolder` 255, expected 0 | step 4 |
| counter: a player is in the zone when its box overlaps the volume (table: 3 rows) | R2 | fails: `counter_test.cpp:143` `{0, 0} == {1, 0}`, the row "1 unit inside" only | step 4 |
| counter: only living players hold the zone or block it (table: 5 rows) | R3, worry 2 | fails: `counter_test.cpp:184` `zoneHolder` 255, expected 0, the three gain rows only | step 4 |
| unlock: the zone unlocks on the tick that brings roundTimer to zoneUnlockTicks (table: F 0, F 3) | R1, decision 129, worry 1 | fails: `unlock_test.cpp:47` `zoneUnlocked` false at `T` 3 | step 4 |
| unlock: RoundEnd keeps the zone fields and the round start resets them (table: F 0, F 3) | R5, decision 157, worry 6 | fails: `unlock_test.cpp:73` `Playing == RoundEnd`, no zone win | step 5 |
| off: with zoneWinTicks 0 or with solo the zone never unlocks or gains or wins (table: W 0, solo) | A4, worry 5 | passes as a guard. No zone line exists to break today | step 1, then always |
| win: the first team to zoneWinTicks wins on the tick with roundTimer U plus W (table: team A, team B) | A3, decision 129, worry 4 | fails: `win_test.cpp:35` `{0, 0} == {3, 0}` | step 5 |
| win: with both counters below zoneWinTicks the team that reaches it first wins (2 subcases) | A3 race, worry 4 | fails: `win_test.cpp:60` `{2, 3} == {3, 3}` | step 5 |
| win: the zone win stands after the dead teams and before the round limit (table: 3 rows + 1 control row) | R4, worry 4 | fails: `win_test.cpp:153` `TeamB == TeamA`, the row "rule 3 before rule 4" only | step 5 |
| load: a map with no zone is an error only when the zone is on (table: 5 rows) | A5, decision 157, worry 7 | fails: `load_test.cpp:61` `ok` true, the two refusal rows only | step 3 |
| load: a world keeps its map and its state after the zone error | A5 "Also" | fails: `load_test.cpp:82` `ok` true | step 3 |
| load: Match::start on boost01 is an error without solo (2 subcases) | A5 "Also", choice 1 | fails: `load_test.cpp:99` `ok` true | step 3 |
| memory: no tick of a round that the zone decides allocates | R6 | fails: `memory_test.cpp:128` `Playing == RoundEnd`, no zone win | step 5 |
| memory: a restored zone state goes on exactly as the run that it came from (table: 4 copy points) | R6 | fails: `memory_test.cpp:172` `zoneUnlocked` false after `T` 3 | step 5 |

Not tested:
- R7: the locked tests of T05, T06, T07, T08, T10 and T44, run by their own labels.
- R8: `[manual]`, two runs of the program. The commands are under Results.

## Acceptance checks

- [x] [test] a counter does not run before the unlock, with an enemy in the zone, or with nobody in the zone.
  - Command: `ctest --preset debug -L T11-zone`.
- [x] [test] A counter keeps its value when the team leaves.
  - Command: `ctest --preset debug -L T11-zone`.
- [x] [test] The first team to `zoneWinTicks` wins the round.
  - Command: `ctest --preset debug -L T11-zone`.
- [x] [test] `zoneWinTicks` 0 switches the zone off.
  - Command: `ctest --preset debug -L T11-zone`.
- [x] [test] `World::load` returns an error when the zone is on and the map has no zone.
  - Command: `ctest --preset debug -L T11-zone`.

## Results

Run on the development Mac on 2026-12-27, before the commit of the code. Windows: CI run on pull request #22, see below.

- Tests of the ticket: `ctest --preset debug -L T11-zone` and `ctest --preset release -L T11-zone` each gave `100% tests passed out of 16`: 15 test cases and the build of the program.
- With only the interface declared, 14 of the 15 cases failed and the case `off:` passed, as `tests.md` expects.
- All tests: `ctest --preset debug` gave `100% tests passed out of 204`, `ctest --preset release` gave `100% tests passed out of 209`. No build printed a compiler warning.
- The locked tests of T05, T06, T07, T08, T10 and T44, run with one `-L` pattern for the six labels: `100% tests passed out of 110` in debug and `out of 114` in release.
- `format-check` and the `lint` build: exit 0.
- Unlock: T08 in commit e76a9ca (decision 253).
- `git diff dbcd79f -- tests/acceptance/T11-zone/` printed nothing.
- R8: the owner ran the two commands on the development Mac on 2026-12-27 and reported `exit=0` for both. The sandbox of the session has no display, so Claude did not run them.

  ```
  build/debug/project341 --ticks 250; echo "exit=$?"
  build/debug/project341 --map boost01 --bots 0 --ticks 250; echo "exit=$?"
  ```
- Tests outside the locked folder: `tests/world_test.cpp` has two more cases, written after review round 1. A negative `zoneWinTicks` switches the zone off, and a crouched player is not in a zone that starts above its box. With `!= 0` in place of `> 0`, and with the standing box in place of the crouched one, the matching case failed.
- Until T12 nobody dies and until T22 no bot moves, so a player who stands in the zone alone wins the round 40 s after the freeze.
- Windows CI: the owner reported on 2026-12-27 that all checks of pull request #22 are green (https://github.com/ok2ju/project-341/pull/22). Its last commit is 30ad63b. Claude did not read the run, because `gh` failed in its sandbox.
- Commit: 09749a1 on branch `T11-zone`, merged to `main` as 010462d (#22).
