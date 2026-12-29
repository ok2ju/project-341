# T19 Bot movement

Status: done
Depends on: T18
Read: PLAN sections 5, 6, 7, 9

## Do

the path follower through `UserCmd` with its readable path, jumps, drops, the jump pad, the stuck rule, avoidance.

## Test scenarios

Folder: tests/acceptance/T19-bot-movement/
Run: `ctest --preset debug -L T19-bot-movement`, and `ctest --preset release -L T19-bot-movement` for the `slow` cases

Tests commit: `9db7f39`, then `3c1c6c7` after the unlock of decision 359. The column "Today" is the result with only the interface declared, before the code. `w1` to `w33` are the worries in the order of the worry line of the plan.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| search: an avoid on a node of the short corridor gives the path through the long corridor | R7, w18 | fails: `search_avoid_test.cpp:37` the path holds the avoided node | step 2 |
| search: an avoid of -1 or the start or the goal or an index outside the graph avoids nothing (table: 4 rows) | R7, w31 | passes with the empty bodies: `avoid` has no effect there. It is a guard for step 2. Fails today as the whole program does | step 1, then always |
| search: an avoid on the only node between the start and the goal gives the empty path | R7 | fails: `search_avoid_test.cpp:89` the path is not empty | step 2 |
| command: every command of a run on arena01 keeps the command rules and steers to the first waypoint | R4, decision 136, w29, w30 | fails: `command_test.cpp:81` the zone node is not reached after 3750 calls | step 3 |
| command: the wish direction of one state is the same for four values of yaw (table: 4 rows) | R4, w30 | fails: `command_test.cpp:107` the command does not move, yaw 0 | step 3 |
| path: the path is the end of the searched path on every call and loses only its first element and follows a new destination | R5, decision 133 | fails: `path_test.cpp:97` the second goal is not reached; `:98` 4150 faults, the first: the path is empty | step 3 |
| path: a refusal gives no command and an empty path and no stuck event (table: 7 rows) | R5, w1 | fails: `path_test.cpp:174` the contrast (a reset, a living player, a goal on the floor) does not move. The seven rows pass with the empty bodies | step 3 |
| reach: the follower reaches the zone and both lane points and both catwalks from every spawn point of arena01 within 30 s each (table: 10 spawn points x 5 goals) | A1, decision 335, w1 to w6 | fails: `follow.h:350` the goal node is not reached after 3750 ticks, 50 times, the first from (-1920 0 24) to the zone | step 3 |
| links: the follower jumps onto a block 40 high and presses jump only for the jump link | R1, w26 | fails: `follow.h:350` not reached after 1250 ticks; `link_test.cpp` no Jump event | step 4 |
| links: the follower drops from a ledge 200 high and reaches a goal on the floor with no stuck event | R2, w26 | fails: `follow.h:350` not reached after 1250 ticks | step 4 |
| links: the follower takes the jump pad of arena01 onto the north shelf and gives no command in the flight | R3, w27, w28 | fails: `follow.h:350` not reached after 3750 ticks; 0 JumpPad events; 0 flight calls | step 4 |
| stuck: a follower that an enemy blocks in the short corridor counts one stuck event and takes the long corridor and reaches the goal | A3, owner answer 3, w16 to w19 | fails: `stuck_test.cpp:73` the follower does not touch the enemy: it was never blocked | step 5 |
| stuck: a follower that stays on its goal counts no stuck event | R6, w20 | fails: `follow.h:350` the goal is not reached | step 3, then a guard for step 5 |
| stuck: a follower in Freeze gives no command and counts no stuck event | R6, w20 | fails: `follow.h:350` the goal is not reached after the freeze. The 250 calls in Freeze pass with the empty bodies | step 3, then a guard for step 5 |
| stuck: a follower with no other route counts one stuck event for each window and keeps its goal | R6 | fails: `stuck_test.cpp:170` the follower does not touch the enemy | step 5 |
| avoid: a teammate inside the 48-unit trace turns the wish by 90 degrees away from it (table: 7 rows) | A2 sidestep, w7 to w10 | fails: `avoid_test.cpp:136` the path is empty after the first step, row "a teammate on the line, gap 4" | step 6 |
| avoid: a follower whose box is in the strip of the human of its team steps out at right angles toward the nearer edge (table: 13 rows) | A2 yield, owner answers 2 and 4, choice 8, w11 to w15 | fails: `avoid_test.cpp:294` the wish is not `-n`, row "left of the centre line"; 11 failures in the table | step 6 |
| crowd: two runs of 1250 ticks with 10 followers and equal seeds give equal hashes and equal stuck events | R8, w32 | fails: `crowd_test.cpp:204` `0 == 10` players left their spawn point. The equal hashes pass with the empty bodies | step 7 |
| crowd: 10 path followers on arena01 count under 10 stuck events in 37500 ticks on each of 3 seeds (`slow`) | A4, owner answer 1, decision 133, w21 to w25 | not run by `ctest --preset debug`. In the debug program it fails: `crowd_test.cpp:179` `0 >= 10` arrivals, 30 times | step 7 |

Not tested: R9, every other test, is the two full runs of `ctest`. `w33`: ctest starts the program once for each case, so each case on `arena01` builds the graph once.

## Acceptance checks

- [x] [test] the path follower reaches the zone, both lane points and both catwalks from every spawn point within 30 s each.
  - Command: `ctest --preset debug -L T19-bot-movement`.
- [x] [test] A path follower sidesteps a teammate inside its 48-unit trace, and steps out of the human's path strip at right angles.
  - Command: `ctest --preset debug -L T19-bot-movement`.
- [x] [test] A blocked path follower counts one stuck event, and its path changes.
  - Command: `ctest --preset debug -L T19-bot-movement`.
- [x] [test] `slow`: the stuck check of section 9 for 10 path followers.
  - Command: `ctest --preset release -L T19-bot-movement`.

## Results

Run on the development Mac on 2026-12-28, before the commit of the code. Windows: CI run on pull request #37, see below.

- All tests: `ctest --preset debug` gave `100% tests passed out of 387`, `ctest --preset release` gave `100% tests passed out of 393`. Both include every case of T19, and the release run includes the `slow` case. No build printed a compiler warning.
- The stuck check (`slow`): 0, 0 and 1 stuck events on the seeds 1, 2 and 3. The limit is under 10.
- A run outside the repo with the same check on 24 seeds gave at most 2 stuck events in a run and at least 40 goals for each follower.
- `format-check` and the `lint` build: exit 0.
- `git diff 3c1c6c7 -- tests/acceptance/T19-bot-movement/` printed nothing. `git diff 9db7f39 3c1c6c7` on that folder shows one changed line, the fixture limit of decision 359.
- `tests/path_follower_test.cpp` has 23 cases and `tests/nav_test.cpp` has a new one, for the rules that no acceptance test covers on its own: the decisions 354 to 358, 361 and 362, and the branches that the review rounds named. 33 rules and branches were removed one at a time from a copy of the code, and at least one case failed each time.
- After review rounds 1 to 3: a stuck follower goes around the blocked nodes (decision 362). These sweeps ran outside the repo, with one standing enemy and a limit of 30 s, on `yardMap()` from (-192, 0) to (192, 0):
  - Enemy at X -64 to 0 and Y -32 to 32, step 0.5: 15,351 positions blocked the follower. No failed arrival, at most 2 stuck events.
  - Enemy at X -160 to 224 and Y -48 to 48, step 2, without the 289 positions that leave no room at the goal: 5,064 positions blocked the follower. 4 failed arrivals, with the enemy at X 174 and Y 8 to 14, where it covers almost the whole goal. The code before this fix had 197.
- Random trips on `arena01` outside the repo, limit 60 s: 1 of 23,031 with no enemy on the path and 9 of 22,969 with one standing enemy on the path did not arrive. The code before the fix of round 3 had 1 and 10. The endless loops among them are in `docs/BACKLOG.md` (decision 363).
- The search of T18 changed, so its timing checks ran again: `nav_generation_s` 0.013, `nav_search_ms` 0.2678, 0.2812 and 0.2732 in three runs. The limits are 2 and 0.4.
- The numbers above are from the runs after these changes.
- Changes from the plan of T19: decisions 354 to 358 and 360 to 363.
- Windows CI: the run of pull request #37 on commit dad4e4f is green, `windows-debug` and `windows-release` (https://github.com/ok2ju/project-341/actions/runs/52372150024). It builds the program and runs the tests.
- Commit: dad4e4f on branch `T19-bot-movement`, after the tests commits 9db7f39 and 3c1c6c7. Merged to `main` as 1faed08 (#37).
