# T13 Spread, recoil and reload

Status: done
Depends on: T12
Read: PLAN sections 8

## Do

spread, recoil, magazine, reserve, reload.

## Test scenarios

Folder: tests/acceptance/T13-spread-recoil-and-reload/
Run: `ctest --preset debug -L T13-spread-recoil-and-reload`

The column "Today" is the state with the interface declared and no weapon code. The criteria are those of the plan of this ticket, and `w1` to `w17` are the worries of its worry line.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| spread: currentSpread follows the formula of PLAN 8 (table: 12 rows) | A1, w1, w2, w3 | fails: `spread_test.cpp:76` the spread is 0, row "grounded, speed 0" | step 3 |
| spread: 10000 seeded offsets fill the disc evenly with two draws each (table: 2 seeds) | A2, decision 148, w4 | fails: `spread_test.cpp:131` mean length 0, expected 16.384 ± 0.328 | step 3 |
| spread: the base row has usable values for the magazine and the spread and the recoil | R3, decision 254 | passes: step 1 gives the row its values. Fails today as the whole program does | step 1, then always |
| recoil: adds and stops at recoilMax and recovers and resets (table: 13 rows) | A3, decision 148, w6, w7, w8, w9 | fails: `recoil_test.cpp:46` pitch 0 after a shot, row "adds: one shot". 9 of the 13 rows fail. The rows "stops: yaw", "stops: a whole magazine", "resets: the next round" and "a dead player" pass as guards | step 5 |
| recoil: the simulation never writes the view angles of a player | A4, w10 | fails: `recoil_test.cpp:248` no recoil on any tick. The angle check passes as a guard: it fails (37 ticks) when `world.cpp:287` clamps the stored pitch | step 5 |
| reload: the round start refills the magazine and the reserve | A5 rule 1, decision 257 | fails: `reload_test.cpp:50` `mag 0, res 0 == mag 30, res -1` after load | step 4 |
| reload: a shot takes one from the magazine and no other tick takes any | A5 rule 2 | fails: `reload_test.cpp:81` `0 == 30` | step 4 |
| reload: nothing refills the magazine or the reserve inside a round | A5 rule 3 | passes as a guard, fails (402 ticks) when the player loop of `world.cpp:280-297` adds 1 to the reserve every 100 ticks | always |
| reload: the key starts a reload when shots are missing and the reserve has some (table: 7 rows) | A5 rule 4, w11 | fails: `reload_test.cpp:142` `0 == 250`, row "magazine 10, infinite reserve". The four "no" rows pass as guards | step 4 |
| reload: an empty magazine starts a reload by itself while fire is held | A5 rule 5 | fails: `reload_test.cpp:159` `1 == 0`, the shot took nothing | step 4 |
| reload: a reload fills the magazine after reloadTicks ticks and allows a shot on that tick (table: 2 rows) | A5 rule 6, w12 | fails: `reload_test.cpp:209` `0 == 250` | step 4 |
| reload: the end of a reload moves shots from the reserve to the magazine (table: 5 rows) | A5 rule 7, w13 | fails: `reload_test.cpp:262` `0 == 250` | step 4 |
| reload: firing cannot interrupt a reload | A5 rule 8, w14 | fails: `reload_test.cpp:290` 250 ticks with a wrong timer | step 4 |
| reload: the key wins over fire on the same tick | A5 rule 9 | fails: `reload_test.cpp:302` 2 shot events | step 4 |
| reload: a full magazine starts no reload while the key stays held | A5 rule 10, w11 | fails: `reload_test.cpp:318` `10 == 30` after the reload time | step 4 |
| reload: a reload never restricts movement | A5 rule 11, w14 | fails: `reload_test.cpp:359` `0 == 201`, no reload runs. The motion check passes as a guard | step 4 |
| reload: an empty magazine with an empty reserve fires nothing and starts nothing | A5 rule 12, w15 | fails: `reload_test.cpp:385` 36 ticks with a shot or a refire wait | step 4 |
| reload: the phases (table: 3 rows) | A5 rule 13, choice 10 | fails: `reload_test.cpp:414` `0 == 250` on the first Playing tick. The row "RoundEnd: an empty magazine" passes as a guard | step 4 |
| reload: the reload timer of a dead player does not run | A5 rule 14, w16 | passes as a guard, fails (`2 == 7`) when the timer of `world.cpp:288` counts for every slot | always |
| shot: a shot lands inside its spread disc around the aim with the recoil (table: 4 rows) | R1, w5 | fails: `shot_test.cpp:125` the shots do not spread, row "at rest". Every row fails | step 5 |
| shot: only a shot draws from the generator and it draws three numbers (table: 5 rows) | R2, w15 | fails: `shot_test.cpp:146` the generator did not move. The rows "idle" and "freeze" pass as guards | step 5 |
| smoke: one scripted round on arena01 runs from the freeze to a round result | A6, w17 | fails: `smoke_test.cpp:177` `0 == 10`, no magazine of `M` - 1 after the first shot. Every other check passes: the run ends by the round limit on tick 11625 with `Draw` | step 5 |
| smoke: two equal runs of the round give equal hashes | A7, w17 | passes as a guard, fails (`firstDifference` 0) when `world.cpp:262` seeds each load differently | always |
| memory: a shot and a reload allocate nothing and keep nothing outside the state (table: 3 copy points) | R4 | fails: `memory_test.cpp:144` `2 == 0`, the two shots took nothing | step 5 |

Not tested here: R5, every other test program, run by `ctest --preset debug` and `ctest --preset release`.

## Acceptance checks

- [x] [test] the spread formula as one table: speeds 0, 80, 200, 320 and 500, airborne, crouched.
  - Command: `ctest --preset debug -L T13-spread-recoil-and-reload`.
- [x] [test] 10,000 seeded offsets lie inside the disc, and their mean radius is two thirds of the disc radius, ±2 %.
  - Command: `ctest --preset debug -L T13-spread-recoil-and-reload`.
- [x] [test] Recoil adds, stops at `recoilMax`, recovers and resets.
  - Command: `ctest --preset debug -L T13-spread-recoil-and-reload`.
- [x] [test] The simulation never writes view angles.
  - Command: `ctest --preset debug -L T13-spread-recoil-and-reload`.
- [x] [test] Every rule under "Ammo and reload" that needs one weapon.
  - Command: `ctest --preset debug -L T13-spread-recoil-and-reload`.
- [x] [test] The smoke test of milestone 3: one scripted round on `arena01` with the default config runs from the freeze to a round result.
  - Command: `ctest --preset debug -L T13-spread-recoil-and-reload`.
- [x] [test] Two equal runs give equal hashes.
  - Command: `ctest --preset debug -L T13-spread-recoil-and-reload`.

## Results

Run on the development Mac on 2026-12-27, before the commit of the code. Windows: CI run on pull request #26, see below.

- Tests of the ticket: the label `T13-spread-recoil-and-reload` ran in `ctest --preset debug` and in `ctest --preset release`. All 25 tests passed in each: 24 test cases and the build of the program.
- With only the interface declared, 20 of the 24 cases failed, as the table expects. The other four are guards.
- All tests: `ctest --preset debug` gave `100% tests passed out of 255`, `ctest --preset release` gave `100% tests passed out of 260`. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- `git diff 398a8c6 -- tests/acceptance/T13-spread-recoil-and-reload/` printed nothing. No locked test of T13 changed.
- Four files of the T12 tests changed by the unlock steps (decision 279). Before the change, three T12 cases failed with the finished rules, and the duel of `memory_test.cpp` depended on the seed.
- Tests outside the locked folders, written after review round 1: `tests/weapon_test.cpp` checks that the recoil recovers while fire is held with no shot, and that a running player shoots with the spread of its speed. Each rule was broken in a temporary copy of `src/`, and only the matching case failed. `tests/move_test.cpp` checks that `isValid` reads `recoilOffset`.
- The program itself was not started: no check of this ticket needs it. Until T14 the camera does not show the recoil, and until T15 the HUD shows no ammunition.
- Windows CI: the owner reported on 2026-12-27 that the Windows run of pull request #26 is green (https://github.com/ok2ju/project-341/pull/26). Its last commit is f7d5443. Claude did not read the run, because `gh` failed in its sandbox.
- Commit: f7d5443 on branch `T13-spread-recoil-and-reload`, after the tests commit 398a8c6 and the T12 unlock commit bb5f540. Merged to `main` as 19db28a (#26).
