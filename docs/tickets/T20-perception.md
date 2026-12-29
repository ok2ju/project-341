# T20 Perception

Status: done
Depends on: T18
Read: PLAN sections 5, 9

## Do

sight, hearing, memory, team knowledge, the "in a fight" state, the beliefs that tests can read.

## Test scenarios

Folder: tests/acceptance/T20-perception/
Run: `ctest --preset debug -L T20-perception`

Tests commit: `08c96a9`. The column "Today" is the result with only the interface declared, before the code. `w1` to `w35` are the worries in the order of the worry line of the plan.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| sight: no belief about a silent enemy behind the bot or behind a wall (table: 3 rows) | A1, w1 to w4 | fails: `sight_test.cpp:87` the contrast row has no belief in 125 calls. The two no-belief rows pass with the empty bodies | step 3 |
| sight: the view is a cone of kViewHalfAngle around the view direction (table: 7 rows) | R1, decision 23, owner answer 1, w30, w31 | fails: `sight_test.cpp:135` and `:136`, the 3 rows that expect a belief | step 3 |
| sight: the ray goes from the eye of the bot to the origin of the enemy (table: 3 rows) | R2, w32 | fails: `sight_test.cpp:187` the standing bot has no belief | step 3 |
| sight: a player that stands on the ray hides nothing (table: 2 rows) | R2 | fails: `sight_test.cpp:227` both rows | step 3 |
| hearing: each sound is heard inside its radius and not outside (table: 5 sounds x 2 distances) | A2, owner answer 4, w5 to w11 | fails: `hearing_test.cpp:121` and `:122`, the 5 inside rows. The 5 outside rows pass with the empty bodies | step 4 |
| hearing: an enemy that walks or moves crouched inside the footstep radius is not heard (table: 3 rows) | A2, w12, w13 | fails: `hearing_test.cpp:184` the row that runs is never heard | step 4 |
| hearing: a heard position is within kHearingError of the real origin | A3, owner answer 4, w14, w15 | fails: `hearing_test.cpp:211` no belief after the first shot | step 4 |
| hearing: a shot of an enemy behind a wall inside the radius is heard | R3 | fails: `hearing_test.cpp:261` and `:262` | step 4 |
| belief: a seen enemy that runs has age 0 and its own origin on every call | R4, w17 | fails: `belief_test.cpp:71` | step 3, then a guard for step 4 |
| belief: two enemies give two beliefs in rising slot order | R4 | fails: `belief_test.cpp:88` no belief about slot 6 | step 3 |
| belief: the last perception decides the source and replaces the belief | R4 | fails: `belief_test.cpp:115`, then `:123` no old belief | step 4 |
| belief: the think after the death of a remembered enemy shows no belief about it | R5, owner answer 3 | fails: `belief_test.cpp:159` the enemy is not seen before its death | step 5 |
| belief: a dead bot shows no beliefs | R5 | fails: `belief_test.cpp:186` no belief before the death | step 5 |
| belief: an inactive slot in clear view gives no belief | R5 | fails: `belief_test.cpp:225` the contrast, the active enemy, is not seen | step 5 |
| belief: a sound of a player that dies in the same tick gives no belief (table: 2 rows) | R5 | fails: `belief_test.cpp:269` and `:270`, the row in which the player lives | step 5 |
| belief: two bots with equal slot and seed hold equal beliefs on every call | R7 | fails: `belief_test.cpp:301` no belief after the first shot | step 4 |
| memory: a belief shows the ages 0 to kMemoryTicks - 1 and is gone at kMemoryTicks | A4, decision 129, w16, w17, w35 | fails: `memory_test.cpp:58` the enemy is not seen in the first 10 calls | step 3 |
| memory: a round start clears the beliefs (table: 3 rows) | A4, decision 129, w18, w19, w21 | fails: `memory_test.cpp:136` no belief before the round start | step 3 |
| memory: the MatchPhase event from Freeze to Playing keeps the beliefs | A4, w20 | fails: `memory_test.cpp:167` the enemy is not seen in the freeze | step 3 |
| team: a bot knows its teammates through walls and enemy information is not shared | A5, owner answer 2, w22 to w25 | fails: `team_test.cpp:74` `inFight(0)` is false; `:76`, `:77`, `:90`, `:105`, `:106` bot 0 has no belief | step 5 |
| fight: a player is in a fight for kFightTicks calls after it deals or takes damage (3 subcases) | A6, decisions 129 and 134, w26 to w29, w35 | fails: `team_test.cpp:140` and `:142` (one hit), `:176` (second hit). The subcase of the miss passes with the empty bodies | step 2 |
| fight: a round start ends every fight (table: 3 rows) | R6, decision 43 | fails: `team_test.cpp:213` no fight before the round start | step 2 |
| refusal: a bot with no reset or with a slot that has no player holds no beliefs (table: 4 rows) | R8 | fails: `refusal_test.cpp:73` the contrast, the bot of slot 0, sees nothing. The four rows pass with the empty bodies | step 5 |
| refusal: inFight is false for a slot outside 0 to 9 and for a team with no reset | R8 | fails: `refusal_test.cpp:113` the contrast, the two teams with a reset, hold no fight. The refusal rows pass with the empty bodies | step 2 |

Not tested:
- R9, the other test programs: `ctest --preset debug` and `ctest --preset release` at plan step 6.
- The command that `think` returns (w33): by the Interface. No test reads it or sends it to the world (w34). Each test sends its own commands, and `holdStill` keeps the view and the crouch of a player.
- The stream `pcg32Seed(seed, 1 + slot)` and the offset formula of choice 10. The tests assert the limits of a heard position and that two bots repeat each other.
- The inclusive limits of choice 7: no row stands at exactly `kViewHalfAngle` or at exactly the radius, because float error would decide it. The rows stand 5 degrees and 16 units on each side.
- The values 800, 400, 400, 400 and 600 of `hearingRadius`: they are `[tune]`, so the tests read the function (w8).
- "Only perception reads enemies" and the known position and health of a teammate: the two Risks of `plan.md` with no command.
- A row of more than `kMaxEvents` events in one tick.

What the tests fix beyond the words of the plan:
The owner reads these with the tests. Each is a reading of the Interface, not a new rule.

1. R5, "a sound of an inactive slot gives no belief": the world gives no event for an inactive slot, and `restoreState` and `load` empty the event list. So no test can make that sound. Two cases stand in for it: an inactive slot with a living body in clear view gives no belief, and a sound of a player that the same tick kills gives no belief. In the second one the bot is slot 5, slot 0 fires first and slot 6 kills it.
2. R5, the death: the enemy dies while the belief is a remembered one (the bot looks away), so the removal of the belief is tested and not only the sight rule. A second enemy keeps its belief with age 2.
3. A3: besides "not all equal", the 20 offsets point into three or four of the four quarters of the plane. This is "a random direction" of the Interface. A direction with an even chance fails it in about 6 of a million seeds.
4. R1: one more row, 50 degrees to the left and 50 degrees up. Each angle alone is inside the limit, and the 3D angle is 65.6 degrees, so the bot does not see the enemy. The enemy of every row is in the air for one loop, at 256 units from the eye of the bot, so the angle has no part from the eye height.
5. A4, memory: the enemy walks away for 1 s after the last perception. The belief keeps the last seen position on every call.
6. A4 and R6, round start: a new round comes by the round limit as a draw, so nobody dies. The belief and the fight also hold in the call of the RoundEnd event. The belief before the round start is a remembered one. The wall of `shots::wallMap` stands between the two spawn points.
7. A2: `hearingRadius` is 0 for `Impact`, `Damage`, `Death`, `ZoneUnlock` and `MatchPhase`. The second part has a contrast row: the same path at a run is heard.
8. A2, the states before the sound: the `Land` row starts 2 units above its rest with a fall speed, and the `Footstep` row starts at full speed with `footstepDistance` 1 unit under `kFootstepDistance`. Each row requires its event and no other sound of the enemy.
9. A5: bot 1 stands 1024 units from the enemy, outside `hearingRadius(WeaponFire)`, because hearing ignores walls.
10. R2: the row "a player on the ray" runs with a teammate and with a second enemy.
11. R4: slot 6 is perceived before slot 5, so the slot order is not the order of the first perception. A `Heard` belief turns into `Seen` at the origin when the bot looks at the enemy again.
12. R8: `reset` on a bot that holds a belief leaves none. The inactive slot of the table is slot 1, whose state has the origin (0, 0, 0) and an enemy 128 units in front of it.
13. The count: 24 test cases for 14 criteria. R4 has three cases, R5 four, A4 three, A2 two, R2 two and R8 two. doctest does not run the later subcases of a case after a fatal check, so only A6 keeps subcases: its fatal checks read the world only.

## Acceptance checks

- [x] [test] a bot has no belief about a silent enemy behind it or behind a wall.
  - Command: `ctest --preset debug -L T20-perception`.
- [x] [test] Each sound except skill use, which T30 tests, is heard inside its radius and not outside; a walking or crouching enemy is not heard.
  - Command: `ctest --preset debug -L T20-perception`.
- [x] [test] A heard position is within 64 units of the real one.
  - Command: `ctest --preset debug -L T20-perception`.
- [x] [test] Memory expires at 5 s, and beliefs clear at round start.
  - Command: `ctest --preset debug -L T20-perception`.
- [x] [test] A bot knows its teammates through walls; an enemy seen by one bot is not known to another.
  - Command: `ctest --preset debug -L T20-perception`.
- [x] [test] A player is in a fight for 2 s after it deals or takes damage, and not after that.
  - Command: `ctest --preset debug -L T20-perception`.

## Results

Run on the development Mac on 2026-12-29, before the commit of the code. Windows: CI run on pull request #39, see below.

- The tests of T20: `ctest --preset debug -L T20-perception` and `ctest --preset release -L T20-perception` gave `100% tests passed out of 25` each: the 24 cases and the build of the program.
- All tests: `ctest --preset debug` gave `100% tests passed out of 412`, `ctest --preset release` gave `100% tests passed out of 418`. Both include `check_includes`. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- `git diff 08c96a9 -- tests/acceptance/T20-perception/` printed nothing, and `git status --porcelain` of that folder printed nothing.
- The code: `src/bots/perception.h` and `.cpp`, `src/bots/bot.h` and `.cpp`, `src/bots/bot_team.h` and `.cpp`, and their entries in `src/CMakeLists.txt`. The decisions 364 to 375 are in `docs/DECISIONS.md`.
- Changes from the plan of T20: the five radius constants behind `hearingRadius` and the function `isRoundStartTick` are new public names (decision 374). Plan step 1 ran together with step 2, because the compiler refuses an unused private field in an empty body.
- No check covers these: the command of `Bot::think`, which T21 and T22 define; the stream of the bot generator and the offset formula (decision 373); the exact inclusive limits of the view angle and the hearing radius (decision 370); "only perception reads enemies", which the review of T21 checks.
- Windows CI: the run of pull request #39 on commit c22f40b is green, `windows-debug` and `windows-release` (https://github.com/ok2ju/project-341/actions/runs/52476009612). It builds the program and runs the tests.
- Commit: c22f40b on branch `T20-perception`, after the tests commit 08c96a9. Merged to `main` as c786efc (#39).
