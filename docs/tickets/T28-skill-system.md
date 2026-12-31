# T28 Skill system

Status: done
Depends on: T26
Read: PLAN sections 6, 7, 8, 14

## Do

the three skill buttons, skill rows, cooldowns, `MatchConfig.skillsOn`, the deliveries and effects that Bolt and Mast use, effect storage, the `SkillUse` event, the reset at round start.

## Do not

build a delivery or an effect that no built character uses.

## Test scenarios

Folder: tests/acceptance/T28-skill-system/
Run: `ctest --preset debug -L T28-skill-system`

Tests commit: `45993fd`. The column "Today" is the result before the code.

Today the program does not compile. The one error of each of its 8 source files is the missing header `sim/skill.h`, which `plan.md` names. Two builds gave the same errors. The column "Today" gives the first failed line with the interface declared and empty bodies (plan step 1): 52 cases fail and 1 passes there. "no skill" means `REQUIRE( skill < skillTable().size() )`, and "no use" means `REQUIRE( uses(world) == useOf(skill, slot) )`.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| tables: each character has one skill of each category and skillOf finds it | R2 | fails: no skill | step 2 |
| tables: every skill row has a cooldown and a timed effect has a duration | R2 | fails: `REQUIRE_FALSE( skillTable().empty() )` | step 2 |
| config: skillsOn is true by default and false in the neutral config | R3 | does not compile. Passes from step 1 on | step 1 |
| buttons: each one uses its own skill and sets its own cooldown (table: 2 characters and each button alone and all at once) | A1a | fails: no skill | step 5 |
| press: a held button uses the skill once and the cooldown counts down to 0 (table: 6 skills) | A1b | fails: no skill | step 5 |
| press: a new press works when the cooldown is over and not one tick earlier (table: 3 presses of 6 skills) | A1b | fails: `CHECK( uses(world) == (n == row.use ? useOf(skill) : "") )` | step 5 |
| conditions: each one alone blocks all three buttons and nothing changes (table: 8 rows of 2 characters) | A1c, ADR 8 | fails: `CHECK( (uses(pressed) != "") == row.isUsed )` in the row in which every condition holds | step 5 |
| no target: the press does nothing and a later press with a target works (table: Shove and Mend) | A1d | fails: no use | step 4 |
| aim: a large recoil changes nothing of a use (table: 2 characters) | A1e | fails: `REQUIRE` of three uses | step 5 |
| weapon: a reload and a switch and a refire wait and a zoom neither block a skill nor change by it (table: 5 rows of 2 characters) | A1f | fails: `CHECK` of three uses | step 5 |
| freeze: a button held through it uses the skill once on the first Playing tick (table: 2 characters) | A1h, R10 | fails: no skill | step 5 |
| event: SkillUse has the user and the skill and the two points of its delivery (table: 6 skills) | R1 | fails: no skill | step 5 |
| solo: a skill that needs another player finds nobody and every other skill works (table: 6 skills) | R14 | fails: no skill | step 5 |
| dash: the velocity and the move of tick T gain the view direction times the amount (table: 5 views and 2 velocities) | A2a, A1g | fails: no skill | step 3 |
| movement skills: the config and the movement of every other player stay (table: Dash and Float) | A1i | fails: no use | step 4 |
| float: the gravity has the factor for exactly durationTicks ticks from tick T on | A2d | fails: no skill | step 4 |
| float: a jump rises by jumpVelocity squared / (2 x gravity x amount) | A2d | fails: no use | step 4 |
| float: the target of a jump pad stays the top of the arc | R11 | fails: no use | step 4 |
| slow field: the centre is where the ray from the eye meets the map or ends (table: 5 rays) | A2b | fails: no skill | step 5 |
| slow field: the owner of the area is its user (table: a user of each team) | A2b, A4 | fails: no use | step 5 |
| slow field: it slows for exactly durationTicks ticks from tick T on | A2b | fails: no skill | step 5 |
| slow field: a running enemy has maxSpeed x amount inside and maxSpeed before and after | A2b, R4 | fails: no skill | step 5 |
| slow field: one tick of an enemy (table: 10 areas and stances) | A2b, R4 | fails: no skill | step 5 |
| slow field: it slows the living enemies of its owner only (table: 2 owners alive and dead) | A4, R4 | fails: no skill | step 5 |
| slow field: a slowed runner makes footsteps only above the walk speed | R5 | fails: no skill | step 5 |
| slow field: it takes the first free place of the array and does nothing without one (table: 5 arrays) | A5 | fails: no use | step 5 |
| guard: the shield absorbs damage before health | A2c | fails: no use | step 4 |
| guard: all points expire durationTicks after the last use (table: first and second use) | A2c, R6 | fails: no skill | step 4 |
| guard: the shield stops at kShieldCap (table: 5 shields before the use) | R6 | fails: no skill | step 4 |
| guard: the end of the time takes the shield and no other end does (table: 3 states) | R6 | fails: `CHECK( playerOf(world, kUser).shield == row.shield )` | step 4 |
| guard: no other player changes | A4 | fails: no use | step 4 |
| shove: an enemy in the cone gets the exact velocity and no other one gets any (table: 13 places) | A2e | fails: no skill | step 3 |
| shove: a wall between the eye and the origin of the enemy blocks it (table: 4 maps) | A2e | fails: no use | step 3 |
| shove: every enemy in the cone gets its own push and the teammates and the user get none | A2e, A4 | fails: no skill | step 3 |
| shove: a user of team B pushes a player of team A and no teammate | A2e, A4 | fails: no skill | step 3 |
| shove: the push adds to the velocity that the enemy has | A2e | fails: no use | step 3 |
| shove: with no direction the push is straight up | R12 | fails: no use | step 3 |
| shove: a pushed enemy stops at the box of another player (table: a teammate and an enemy) | A3 | fails: no skill | step 3 |
| shove: a pushed enemy stops at a wall | R13 | fails: no use | step 3 |
| mend: it finds the living teammate with the smallest angle to the view (table: 11 places) | A2f, A4 | fails: no skill | step 4 |
| mend: a teammate behind a wall is no target and the next one is (table: alone and with another one) | A2f | fails: no skill | step 4 |
| mend: the line of sight runs from the eye to the origin of the teammate (table: 2 low walls) | A2f | fails: no use | step 4 |
| mend: a user that looks down at itself finds nobody | A2f | fails: no use | step 4 |
| mend: the target gains 1 health every durationTicks / amount ticks and nobody else gains any (table: 4 pairs of slots) | A2f, A4, R8 | fails: no skill | step 4 |
| mend: health stops at 100 and a point at 100 is lost | R7 | fails: no skill | step 4 |
| mend: a new heal replaces the running one (table: the same user and another one) | R7 | fails: no skill | step 4 |
| mend: a target that dies stays dead with no health | R7 | fails: no use | step 4 |
| mend: the heal ends in RoundEnd and gives no point there (table: Playing and RoundEnd) | R7 | fails: no skill | step 4 |
| death: it ends the three effects of the victim and its area goes on (both slots as the victim) | R9 | fails: `CHECK( running(dead.gravityEffect) == kNotRunning )` | step 5 |
| round end: the gravity and the shield time and the cooldowns and the areas go on | R9 | fails: `CHECK( player.shieldEffect.ticksLeft == left )` | step 5 |
| match end: no cooldown and no effect and no area counts (table: Playing and MatchEnd) | ADR 8 | fails: `CHECK( cooldown == left )` in the row Playing | step 5 |
| round start: no cooldown and no effect and no area is left and play goes on as without them | A6 | fails: no skill | step 5 |
| memory: a script with all six skills allocates nothing and keeps nothing outside the state (two runs and 6 copy points) | A7 | fails: no skill of the script is used | step 5 |

Reading order: `skills.h`, `use_test.cpp`, `movement_skill_test.cpp`, `slow_field_test.cpp`, `guard_test.cpp`, `shove_test.cpp`, `mend_test.cpp`, `round_test.cpp`, `memory_test.cpp`.

Not tested:

- R15: the other test programs, at plan step 8. See "Older tests".
- M1 and M2: commands in `plan.md`. No test here compares a row with the numbers of PLAN 14.
- A crouched enemy in Slow field (night choice 14 is open for the owner). The tests assert nothing about it.
- "The test holds a tune value as a literal" is a rule for the tests. See the run with other rows below.
- Windows.

Before the program compiles, the unlock step must add `SkillUse` to `tests/acceptance/T12-base-weapon-and-damage/shots.h` ("Invalidates" of `plan.md`), because `skills.h` includes that file.

### Proof that the tests can pass and can fail

A reference implementation of the Interface was written outside the repo only for this proof. All 53 cases pass with it, in debug with the sanitizers and in release. The program takes about 0.3 s.

128 broken variants of the reference were compiled and run in debug. Each one fails at least one case. They cover the worry line. In the first pass one variant passed: a tie between two teammates at equal angles went to the higher slot. Their distances differed, so the angles were not equal in floating point. The row now uses one distance for both. The case "solo" passed with empty bodies, because it compared skill IDs that were all `kNone`. It now reads the delivery from the row.

The night review added five cases, two rows of a table and one row of another (see `night-test-review.md`). After that all 128 variants still fail. The faults that the new cases and rows aim at have no variant of their own: that run was blocked by the permission check.

The tests read the [tune] values: all 53 cases also pass with other numbers in every row (cooldown, duration, range, radius, angle and amount) and with a `kShieldCap` of 60.

### Older tests

All 649 tests of the `debug` preset and all 658 of the `release` preset passed with the reference implementation before the night review, the 48 cases of that time included. The review ran only the program of T28 again. Only the changes of T12 and T16 that "Invalidates" of `plan.md` names were made to locked files, in the copy outside the repo. R15 runs both presets with the real code.

## Acceptance checks

- [x] [test] one test for each rule under "Skill mechanism" except `held`.
  - Command: `ctest --preset debug -L T28-skill-system`, the cases `buttons:`, `press:`, `conditions:`, `no target:`, `aim:`, `weapon:`, `freeze:`, `event:`, `solo:` and `movement skills:`.
- [x] [test] One test for each delivery and each effect of the six skills, with the values of their rows.
  - Command: the same command, the cases `dash:`, `slow field:`, `guard:`, `float:`, `shove:` and `mend:`.
- [x] [test] Knockback from a skill stops at a player box.
  - Command: the same command, the case `shove: a pushed enemy stops at the box of another player`.
- [x] [test] Control skills do not affect teammates; Protect skills do not affect enemies.
  - Command: the same command, the cases `shove: every enemy in the cone`, `shove: a user of team B`, `slow field: it slows the living enemies`, `guard: no other player changes` and `mend: it finds the living teammate`.
- [x] [test] A full area array blocks the skill and starts no cooldown.
  - Command: the same command, the case `slow field: it takes the first free place`.
- [x] [test] No effect is left after a round start.
  - Command: the same command, the case `round start:`.
- [x] [test] No allocation in `tick`; two equal runs give equal hashes.
  - Command: the same command, the case `memory:`.

`plan.md` adds two `[manual]` checks:

- [x] M1: the six rows equal PLAN 14.
  - Command: `grep -nE '^\| (Dash|Slow field|Guard|Float|Shove|Mend) ' docs/PLAN.md` beside the table in `src/sim/skill.cpp`.
- [x] M2: the bots play as before.
  - Command: `build/release/project341 --headless --ticks 75000 --seed 1`.

## Results

Run on the development Mac on 2026-12-29, in a night run, before the commit of the code. Windows not verified.

- The tests of the ticket: `ctest --preset debug -L T28-skill-system` runs 53 cases and the build check, and all pass. They pass in release too.
- All tests: `ctest --preset debug` gave `100% tests passed out of 654`, `ctest --preset release` gave `100% tests passed out of 663`. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- M1: no value differs. A dash of PLAN is 0 in the code.
- M2: `matches=1 winners=b rounds_a=3 rounds_b=9 draws=0 kills_a=38 kills_b=51 stuck=5 invalid=0`, as before the change. `tick_ms_p99` is 0.36. The hash is now `9d5cec7373dc54ae`, because the state has new fields. `docs/BUILDING.md` has the new value.
- `git diff 45993fd -- tests/acceptance/T28-skill-system/` printed nothing, and `git status --porcelain` of that folder printed nothing.
- Locked tests of older tickets: T12 (commit d3fd4ab) and T16 (commit ced67fc) changed in the step "unlock", before the code. Decision 503 has the reason. The code step changed none.
- `tests/support/neutral_config.h` changed: `skillsOn` is false in the neutral config.
- **Not verified:** how the skills feel in play. They have no picture and no sound before T29, and the bots use none before T30. T31 judges them.
- **Open for the owner:** a crouched player in Slow field nearly stands still (decision 501). A Dash or a Shove that points into the ground becomes horizontal speed, and very close to the vertical it lifts the player off the ground (decision 507).
- Decisions 488 to 507 are in `docs/DECISIONS.md`. All were night choices. The owner accepted them on 2026-12-31 (decision 665).
- The code: `src/sim/skill.h` and `skill.cpp` are new. Changed: `character`, `game_event.h`, `match_config.h`, `move`, `weapon`, `world` and `world_state.h` in `src/sim`, and `sounds.cpp` in `src/audio`.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
