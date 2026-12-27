# T12 Base weapon and damage

Status: done
Depends on: T10
Read: PLAN sections 5, 8

## Do

the weapon table with the base weapon row, firing, traces against hit volumes, hit zones, falloff, damage steps 1, 5 and 6 with the `shield` field, death, the kill and death counts, the `WeaponFire`, `Impact`, `Damage` and `Death` events. Damage steps 2 to 4 come with the first weapon or effect that uses them.

## Test scenarios

Folder: tests/acceptance/T12-base-weapon-and-damage/
Run: `ctest --preset debug -L T12-base-weapon-and-damage`

The column "Today" is the state with the interface declared and no weapon code. The criteria are those of the plan of this ticket.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| damage: hits to kill by zone and range (table: 4 ranges x 3 zones) | A1, decision 123, w1 | fails: `shots.h:326` no `Damage` event, row "close Body" | step 5 |
| damage: the shield absorbs before health (table: 5 rows) | A3, decisions 131 and 235, w4 | fails: `shots.h:326` no `Damage` event | step 5 |
| damage: traceDamage follows the falloff line and rounds down (table: 10 rows) | R4, decisions 22 and 131, w1 | fails: `damage_test.cpp:208` `0 == 10`, every row | step 3 |
| damage: the base row is a hitscan weapon with usable values | R7 | passes: step 1 returns the base row. Fails today as the whole program does | step 1, then always |
| zones: the head box comes first and the entry point decides the legs (table: 10 rows, each on `traceShot` and as a fired shot) | A2, w2, w3 | fails: `hit_zone_test.cpp:102` `None == Head`, row "head first" | step 5. The `traceShot` checks at step 2 |
| zones: hitVolumes holds the body box and the head box inside its top (table: standing, crouched) | A2 "Also", w3 | fails with zero boxes: `hit_zone_test.cpp:138` | step 2 |
| zones: a trace hits the first enemy or the map (table: 6 rows) | R3, w5, w6 | fails: `hit_zone_test.cpp:236` `255 == 6`, row "two enemies on the line" | step 2 |
| targets: a shot passes a teammate (table: 1 row + 1 control row) | A4, w5 | fails: `shots.h:326` no `Impact` event | step 5 |
| targets: a dead player does not stop a shot (table: 2 rows) | A5, w5 | fails: `shots.h:326` no `Impact` event | step 5 |
| fire: fire is ignored outside Playing (table: Freeze, RoundEnd, MatchEnd + 1 control) | A6, w7 | fails: `fire_test.cpp:79` no `WeaponFire` on the first Playing tick after the freeze. The three "no shot" rows pass as guards | step 5 |
| fire: the refire timer allows one shot per fireInterval (table: 4 rows) | R1, decisions 129 and 131, w8 | fails: `fire_test.cpp:146` shots at `` and not at `1 13 25` | step 4 |
| fire: a shot at a wall emits WeaponFire and Impact from the eye (table: standing, crouched, pitch 120, solo) | R2 | fails: `fire_test.cpp:190` no event | step 4 |
| fire: a shot that kills emits its four events in order (table: standing, crouched) | R2, decision 157 | fails: `fire_test.cpp:236` no event | step 5 |
| kill: the kill of the last enemy ends the round in the same tick (table: 3 rows) | A7, w9 | fails: `kill_test.cpp:59` the victim is alive | step 5 |
| kill: the counts go to the shooter and the victim and last for the match (table: 2 rows) | A8, decision 157, w10 | fails: `kill_test.cpp:104` the victim is alive | step 5 |
| kill: a dead player stops at health 0 and does not act | R5, w4 | fails: `shots.h:326` no `Damage` event | step 5 |
| kill: a round start clears shield and refire timer and keeps the counts | R6, decision 157, w10, w11 | fails: `kill_test.cpp:211` `kills` 0, expected 2 | step 5 |
| memory: no tick of a fight allocates | R8 | fails: `memory_test.cpp:130` no kill in 1201 ticks | step 5 |
| memory: a restored fight goes on exactly as the run that it came from (table: 3 copy points) | R8 | fails: `memory_test.cpp:162` no kill | step 5 |

Not tested here: R9, every other test program, run by `ctest --preset debug` and `ctest --preset release`.

## Acceptance checks

- [x] [test] hits to kill as one table: body, head and legs at close range, at `falloffStart`, halfway and at `falloffEnd`, each derived from one shot.
  - Command: `ctest --preset debug -L T12-base-weapon-and-damage`.
- [x] [test] The head box is tested first; the leg split; crouched volumes.
  - Command: `ctest --preset debug -L T12-base-weapon-and-damage`.
- [x] [test] A shield set through `restoreState` absorbs damage before health.
  - Command: `ctest --preset debug -L T12-base-weapon-and-damage`.
- [x] [test] A shot passes through a teammate and hits the enemy behind.
  - Command: `ctest --preset debug -L T12-base-weapon-and-damage`.
- [x] [test] Dead players are not hit.
  - Command: `ctest --preset debug -L T12-base-weapon-and-damage`.
- [x] [test] Fire is ignored in `Freeze` and `RoundEnd`.
  - Command: `ctest --preset debug -L T12-base-weapon-and-damage`.
- [x] [test] Killing the last enemy ends the round.
  - Command: `ctest --preset debug -L T12-base-weapon-and-damage`.
- [x] [test] A kill counts for the attacker, and a death for the victim.
  - Command: `ctest --preset debug -L T12-base-weapon-and-damage`.

## Results

Run on the development Mac on 2026-12-27, before the commit of the code. Windows: CI run on pull request #24, see below.

- Tests of the ticket: `ctest --preset debug -L T12-base-weapon-and-damage` and `ctest --preset release -L T12-base-weapon-and-damage` each gave `100% tests passed out of 20`: 19 test cases and the build of the program.
- With only the interface declared and `hitVolumes` returning zero boxes, 18 of the 19 cases failed and the case `damage: the base row ...` passed, as `tests.md` expects.
- All tests: `ctest --preset debug` gave `100% tests passed out of 228`, `ctest --preset release` gave `100% tests passed out of 233`. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- Hits to kill of the base weapon for body, head and legs: 5, 3, 6 at close range and at `falloffStart`, 7, 4, 8 halfway, and 9, 5, 10 at `falloffEnd`.
- `git diff 87e21ca -- tests/acceptance/T12-base-weapon-and-damage/` printed nothing. No locked test changed.
- Tests outside the locked folder: `tests/weapon_test.cpp` has four cases, written after review round 1: a shot starts at the eye after the move, the pitch limit on both sides, the order at an equal hit fraction, and the refire timer in `RoundEnd`. Each rule was broken in a temporary copy of `src/`, and only the matching case failed.
- The program itself was not started: the sandbox of the session has no display, and no check of this ticket needs it.
- Until T14 and T16 a shot has no tracer and no sound. Until T22 no bot fires, so a human can kill idle players and win rounds.
- Windows CI: the owner reported on 2026-12-27 that all checks of pull request #24 are green (https://github.com/ok2ju/project-341/pull/24). Its last commit is 0b6dda2. Claude did not read the run, because `gh` failed in its sandbox.
- Commit: 0b6dda2 on branch `T12-base-weapon-and-damage`, after the tests commit 87e21ca, merged to `main` as b1d734d (#24).
