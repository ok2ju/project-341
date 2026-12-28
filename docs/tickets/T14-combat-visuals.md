# T14 Combat visuals

Status: done
Depends on: T08, T13
Read: PLAN sections 5, 10

## Do

box-built players in team colours with code-driven leg and torso motion, weapon view, tracers, sparks, hit flash, the death burst and the hidden model of a dead player, the particle pool, the camera drawn with `recoilOffset`.

## Test scenarios

Folder: tests/acceptance/T14-combat-visuals/
Run: `ctest --preset debug -L T14-combat-visuals`

Tests commit: `1f7a98a`. The column "Today" is the result with only the interface declared, before the code.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| pool: 4096 particles cause no allocation and the pool never passes its limit | A1, w1, w2, w3 | fails: `pool_test.cpp:172` `0 == 4096`, no particle was accepted | step 2 |
| pool: a particle leaves the pool after its ticks and the others keep their values (table: 6 particles) | rule of `advance`, w3 | fails: `pool_test.cpp:241` `add` returns false | step 2 |
| effects: each event adds the particles of its row (table: 9 rows and every other event type) | A2 table, w5, w6, w7, w8 | fails: `effects_test.cpp:216` `0 Tracer, 0 Spark, 0 HitFlash, 0 DeathBurst == 1 Tracer, 6 Spark, 0 HitFlash, 0 DeathBurst`, row "Impact on the map". 8 of the 9 rows fail. The row "Impact on a player with pos = pos2" and the seven other event types pass as guards | step 3 |
| effects: a fight adds no particle to effects that get no event | A2 "no event, no effect", decision 132, w4 | passes as a guard, fails (`effects_test.cpp:288`, 378 ticks, first on tick 13) when `tickEffects` adds a particle for each dead player of the state | always |
| effects: two different states give the same particles for the same events | A2 "the state alone", w4 | fails: `effects_test.cpp:325` `0 Tracer, ... == 2 Tracer, 6 Spark, 1 HitFlash, 0 DeathBurst` | step 2 |
| effects: the events of a tick give the tracer and the sparks and the flash and the burst of a shot (3 subcases) | A2 "the real path", w5, w6, w7, w8 | fails: `effects_test.cpp:347`, `:360` and `:372`, no particle in each subcase | step 3 |
| camera: the view is the view angles plus recoilOffset of the current state (table: 6 rows) | R1, w15 | fails: `camera_test.cpp:89` the yaw has no recoil, row "current (3, -2) and previous (1, 1)". The two pitch rows and the shot row fail too (`:131` `33.1126 <= 1.636`). The rows "(0, 0)" and "another slot" pass as guards | step 4 |
| models: each team has its colour of PLAN 10 and a side swap changes no colour | R2, decision 223, w10 | fails: `model_test.cpp:94` `teamColor(0)` is not the colour of team A, then `:110` `0 == 9` models | step 3 |
| models: the head part is the head box and the rest pose stays inside the body box (table: 24 rows and 2 rows for a new slot) | R3, w11, w12 | fails: `visuals.h:139` no model for slot 5, first row | step 3 |
| models: a dead player and an inactive slot and the view slot have no model | R4, decision 132, w9 | fails: `model_test.cpp:207` `"" == "1 2 4 5 6 8"`. The three "no model after the kill" checks pass as guards | step 3 |
| models: legSwing follows the ground speed and the tick (table: 6 rows) | R5, decision 132, w13 | fails: `model_test.cpp:311` `0 > 15`, row "grounded at kStrideFullSpeed". The other five rows pass as guards | step 3 |
| models: a running player swings its legs against each other and twists its torso | R5, decision 132, w13 | fails: `model_test.cpp:354` `0 > 15`, no tick with a swing | step 3 |
| weapon view: the parts lie at the lower right behind the near plane and a dead or inactive view slot has none (table: 3 states and 2 window sizes) | R6, decision 27, w14 | fails: `weapon_view_test.cpp:62` `0 >= 1` parts | step 3 |

The worries:
- w1 the pool passes 4096 or allocates. w2 a full pool corrupts a stored particle. w3 a particle never leaves the pool.
- w4 an effect appears with no event, from health or the alive flag or a position in the state.
- w5 sparks appear on a player hit. w6 a tracer ends away from the end point of the shot. w7 the hit flash is away from the hit point. w8 the death burst is at the wrong spot or comes twice.
- w9 a dead player or the view slot still has a model. w10 a team has the wrong colour or the colour follows the side.
- w11 the head part leaves the head box when crouched or between two ticks or with a turned yaw. w12 a part of the rest pose leaves the body box.
- w13 legs swing at rest or in the air or both the same way.
- w14 the weapon view is outside the lower right or in front of the near plane or shown for a dead player.
- w15 the camera ignores `recoilOffset` or blends it or passes 89 degrees of pitch.

Not tested: the `[manual]` check, and the drawing with OpenGL.

## Acceptance checks

- [x] [test] 4096 particles cause no allocation, and the particle limit is never exceeded.
  - Command: `ctest --preset debug -L T14-combat-visuals`.
- [x] [test] Every effect of this ticket starts from a `GameEvent`.
  - Command: `ctest --preset debug -L T14-combat-visuals`.
- [x] [manual] `project341 --ticks 1250` in a debug build exits with code 0 and logs no `GL error` line.
  - Command: `build/debug/project341 --ticks 1250`.
  - Pass: exit code 0, and no log line contains `GL error`.

## Results

Run on the development Mac on 2026-12-28, before the commit of the code. Windows: CI run on pull request #28, see below.

- The `[manual]` check: the owner ran `build/debug/project341 --ticks 1250` on the final code of `src/` and `assets/`, because the sandbox of Claude has no display. Exit code 0, no line contains `GL error`, and the log ends with `ticks=1250 frames=2422`.
- A play run with shots, `build/debug/project341`, because a `--ticks` run fires none and only a debug build logs `GL error`. The owner was asked to shoot a wall and an idle enemy at contact range and to kill the enemy, and reported a pass. The log has no `GL error` line and ends with `ticks=4014 frames=7943`.
- The look and feel of the effects stays with the gate T17. Its list has the tracers, the hit flash and the weapon view, but not the sparks, the death burst or the player models.
- Tests of the ticket: all 14 passed in `ctest --preset debug` and in `ctest --preset release`: 13 test cases and the build of the program.
- With only the interface declared, 12 of the 13 cases failed, as the table expects. The other one is a guard.
- All tests: `ctest --preset debug` gave `100% tests passed out of 277`, `ctest --preset release` gave `100% tests passed out of 282`. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- `git diff 1f7a98a -- tests/acceptance/T14-combat-visuals/` printed nothing. No locked test changed.
- Tests outside the locked folders, written after the review rounds 1 to 3: `tests/effects_test.cpp` checks the motion of particles, the direction of sparks, the tracer of a short and of a vertical shot, where and how large a point is drawn, a hit at contact range, a hit on the view player, a hit on a running player, and the legs in `MatchEnd`. 13 rules were broken one at a time in a temporary copy, and at least one case failed each time.
- Windows CI: the owner reported on 2026-12-28 that the Windows run of pull request #28 is green (https://github.com/ok2ju/project-341/pull/28). Its last commit is 1a38d2c. Claude did not read the run, because `gh` failed in its sandbox.
- Commit: `feat: add combat visuals (T14)` on branch `T14-combat-visuals`, after the tests commit 1f7a98a.
