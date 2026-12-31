# T30 Bot skill and weapon use

Status: done
Depends on: T22, T27, T28
Read: PLAN sections 8, 9, 14

## Do

the trigger routine, the aim rules per delivery, the skill-use chance, weapon choice by range, zoom use.

## Test scenarios

Folder: tests/acceptance/T30-bot-skill-and-weapon-use/
Run: `ctest --preset debug -L T30-bot-skill-and-weapon-use`, and `ctest --preset release -L T30-bot-skill-and-weapon-use` for the `slow` cases

Tests commit: `94e1daa`. The column "Today" is the result before the code.

Today the program does not compile. The one error of each of its 8 source files is the missing header `bots/skill_use.h`, which `plan.md` names. A debug and a release build give the same errors. The column "Today" gives the first failed line with the interface declared, empty bodies and empty new columns (plan step 1): 50 cases fail and 2 pass there. The 2 that pass are guards.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| trigger: every skill row has a trigger and a threshold | A4 | fails: `CHECK( hasTrigger )`, got `false` | step 2 |
| trigger: engage needs a visible enemy from t1 to t2 units away (table: 2 skills) | A1 | fails: `REQUIRE( row.botTrigger == BotTrigger::Engage )`, got `0 == 1` | step 5 |
| trigger: engage aims at the believed origin of the nearest visible enemy | A1 | fails: `REQUIRE( farUnits <= row.t2 )`, got `150 <= 0` | step 5 |
| trigger: enemy_group needs t1 beliefs within t2 units of one of them | A1 | fails: `REQUIRE( row.botTrigger == BotTrigger::EnemyGroup )`, got `0 == 2` | step 5 |
| trigger: enemy_group aims at the middle of the largest group | A1 | fails: `REQUIRE( aim.has_value() )`, got `false` | step 5 |
| trigger: cover_retreat needs health under t1 and a visible enemy within t2 units | A1 | fails: `REQUIRE( row.botTrigger == BotTrigger::CoverRetreat )`, got `0 == 3` | step 5 |
| trigger: ally_low needs a hurt living teammate in reach and in sight | A1 | fails: `REQUIRE( row.botTrigger == BotTrigger::AllyLow )`, got `0 == 4` | step 5 |
| trigger: ally_low needs a clear ray from the eye to the origin (table: 3 rows) | A1 | fails: `CHECK( scene.aim(row).has_value() == test.isUse )`, got `false == true` | step 5 |
| trigger: ally_low takes the teammate with the lowest health (table: 3 rows) | A1 | fails: `REQUIRE( row.t1 > 3.0f )`, got `0 > 3` | step 5 |
| trigger: fight_start needs a new fight within t1 units | A1 | fails: `REQUIRE( row.botTrigger == BotTrigger::FightStart )`, got `0 == 5` | step 5 |
| trigger: None gives no use and the delivery self gives no aim point | A1 | fails: `REQUIRE( aim.has_value() )`, got `false` | step 5 |
| aim: aim_point goes to the floor under the group (table: 4 rows) | R1 | fails: `REQUIRE( row.t2 >= 200.0f )`, got `0 >= 200` | step 5 |
| aim: a point beyond the range of the row gives no use (table: 4 skills) | R1 | fails: `REQUIRE( aim.has_value() )`, got `false` | step 5 |
| chance: 10000 draws give the chance of each difficulty within 2 points | A2 | fails: `REQUIRE( chance > 0.0f )`, got `0 > 0` | step 2 |
| chance: a bot draws on decision calls only and with the chance of its difficulty (table: 5 levels) | R6 | fails: `REQUIRE( duel.gunner().target() == kEnemy )`, got `-1 == 5` | step 5 |
| press: Dash goes toward the enemy | R2 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| press: Slow field lands on the floor under the group | R2 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| press: Guard gives its shield and Float its gravity (table: 2 skills) | R2 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| press: Shove pushes the enemy away | R2 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| press: Mend heals the hurt teammate and not the other one (table: 3 rows) | R2 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| press: a press lasts one call and the next decision gives the next one | Interface, "Skill use of a Bot" | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| press: Guard comes in the call of its draw while Dash turns the view | Interface, "Skill use of a Bot" | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| press: Slow field goes to a group that the bot only remembers | A1, night choice 2 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| press: two waiting skills aim one after the other | Interface, "Skill use of a Bot" | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| turn: a bot turns to a skill at its turn speed and presses on arrival (table: 2 scenes and 5 levels) | R3 | fails: `REQUIRE( isPressed )`, got `false` | step 5 |
| wait: a waiting skill ends with no press when its trigger ends (table: 5 rows) | R4 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| wait: a skill that ended is drawn again in the next decision and not before | R4 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| wait: a skill waits for its aim for kSkillAimTicks calls at most | R4 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| refusal: a bot presses no skill that it cannot use (table: 7 rows) | R5 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| fight start: Guard comes once for each change of the goal to Fight | R7 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| fight start: an enemy that comes near later gives no Guard | R7 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| reaction: a visible enemy gives no skill before its reaction ends (table: 4 skills) | R8 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| reaction: an enemy that joins a group counts after its own reaction | R8 | fails: `REQUIRE( difficultyRow(kSureLevel).skillUse == 1.0f )`, got `0 == 1` | step 5 |
| choice: the signature weapon inside its range and with ammunition | A3 | fails: `REQUIRE( row.botRangeMax > row.botRangeMin + 2.0f )`, got `0 > 2` | step 4 |
| choice: a bot in a duel switches once to the weapon of the distance (table) | A3, R9 | fails: `REQUIRE( duel.sees(kEnemy) )`, got `false` | step 4 |
| choice: a bot does not turn a running switch back | R9 | fails: `REQUIRE( duel.player().switchTimer > 0 )`, got `0 > 0` | step 4 |
| choice: a bot with no target keeps its weapon (table: 5 rows) | R9 | passes as a guard. Fails when a bot with no target takes its base weapon | always |
| reload: the weapon in hand decides and not the other one (table: 11 rows) | R9 | fails: `CHECK( wrongKeys == 0 )`, got `31 == 0` | step 4 |
| reload: a bot fills its empty signature weapon after the switch | R9 | fails: `CHECK( keyCalls == 1 )`, got `0 == 1` | step 4 |
| stop: the scatter gun fires in a strafe and the long rifle at rest | R11 | fails: `REQUIRE( duel.sees(kEnemy) )`, got `false` | step 4 |
| stop: in a switch the new weapon decides (table: 2 rows) | R11 | fails: `REQUIRE( switchCalls > 1 )`, got `0 > 1` | step 4 |
| zoom: a bot with the long rifle fires every shot at a far target zoomed | R10 | fails: `CHECK( unzoomedFire == 0 )`, got `452 == 0` | step 4 |
| zoom: a bot zooms beyond kZoomDistance and not at it (table: 2 rows) | R10 | fails: `CHECK( (zoomCalls > 0) == isBeyond )`, got `false == true` | step 4 |
| zoom: no zoom button when a condition is false (table: 10 rows) | R10 | fails: `CHECK( zoomCalls == (row.isZoom ? kDecisionTicks : 0) )`, got `0 == 31` | step 4 |
| zoom: no zoom button in a command that moves the bot | R10 | fails: `REQUIRE( duel.bot.goal().kind == GoalKind::Retreat )`, got `Fight == Retreat` | steps 3 and 4 |
| retreat: a hurt bot goes to the living Mast of its team (table: 5 rows) | A6 | fails: `CHECK( goal.kind == wanted.kind )`, got `Hold == Retreat` | step 3 |
| retreat: the nearest teammate is the one with the shortest travel time | A6 | fails: `CHECK( goal.kind == wanted.kind )`, got `Hold == Retreat` | step 3 |
| retreat: no retreat without a teammate that can heal (table: 6 rows) | A6 | passes as a guard. Fails with no health limit, with a dead or unreachable healer and with a bot that heals itself | always |
| retreat: a bot walks to its teammate with an enemy in view (table: 2 rows) | R12 | fails: `REQUIRE( duel.world.state().tick < static_cast<std::uint64_t>(3 * kDecisionTicks) )`, got `93 < 93` | step 3 |
| hearing: a skill use is heard inside kSkillUseRadius and not outside | A5 | fails: `CHECK( hearingRadius(EventType::SkillUse) == kSkillUseRadius )`, got `0 == 600` | step 2 |
| match: two equal runs with skills give equal hashes | R13 | fails: `CHECK( uses > 0 )`, got `0 > 0` | step 5 |
| smoke: bots use each skill of Bolt and Mast in three matches on arena01 | A7, slow, release only | fails: `CHECK( uses[i] > 0 )`, got `0 > 0` | step 5 |

Many cases of `press_test.cpp` first need a difficulty that uses a skill in every decision (`requireSureLevel`), so their first failed line is that one until plan step 2.

Reading order: `botskills.h`, `trigger_test.cpp`, `chance_test.cpp`, `press_test.cpp`, `weapon_test.cpp`, `zoom_test.cpp`, `retreat_test.cpp`, `hearing_test.cpp`, `match_test.cpp`.

Not tested:

- R14: the other test programs, at plan steps 6 and 7. See "Older tests".
- M1, M2 and M3: commands in `plan.md`. No test here compares the numbers of the new columns with PLAN. That is M1.
- With several visible enemies, `plan.md` does not say whether `engage` takes the nearest of all or the nearest of those in its range. No test decides it.
- A bot at the edge of a weapon range can switch again when the distance changes. `plan.md` accepts this risk. The duel test allows one switch at a fixed distance, and the smoke test prints the switches of each seed.
- A test cannot see that `drawSkillUse` draws no number when no skill has a use, because the generator is internal.
- No test sees that two skills use two draws in one decision.
- A reload of a signature weapon with exactly one shot in reserve has no row.
- Windows.

Before the program compiles, the unlock step must change `decide.h` of T21 as "Invalidates" of `plan.md` says, because `botskills.h` includes it. The T22 change belongs to the same step.

### Proof that the tests can pass and can fail

A reference implementation of the Interface was written in a temporary folder outside the repo, only for this proof. Nothing under `src/` of the repo changed. All 51 fast cases pass with it, in debug with the sanitizers and in release. The slow case passes in release.

Smoke test with the reference, in release. It takes about 22 s:

| Seed | Kills | Stuck | Weapon switches | Dash | Slow field | Guard | Float | Shove | Mend |
|---|---|---|---|---|---|---|---|---|---|
| 1 | 83 | 6 | 138 | 18 | 34 | 11 | 92 | 5 | 49 |
| 2 | 83 | 5 | 156 | 20 | 35 | 18 | 83 | 8 | 49 |
| 3 | 86 | 2 | 151 | 21 | 28 | 19 | 86 | 11 | 48 |

124 broken variants of the reference were compiled and run in release without the slow case. 122 fail at least one case. The two others:

- One leaves out the reset of a dead bot. It changes nothing that a test can see, because the start of a round resets the bot too.
- One does not reload a signature weapon with exactly one shot in reserve. No rule makes that number special.

17 of the variants came with the review of the tests. Before the review, 9 of these 17 passed all cases. Two more variants of the hearing radius of a skill (0 and 100 units too far) failed before the review, and `hearing_test.cpp` did not change after that.

With other values in the `[tune]` numbers (triggers, weapon ranges, chances, retreat, zoom distance, hearing radius, magazine) all 52 cases pass. This run first showed three cases that depended on the value 2 of `t1` of Slow field or on an early skill use. They are fixed.

### Older tests

With the reference and the two changes under "Invalidates", T20, T21, T22 and T23 with their slow cases, `tests/bot_test.cpp` and `tests/gunner_test.cpp` pass in release: 115 cases. This includes the 20 matches of T22. T24, T26 and the other programs were not run with it.

### The build folder

The dependency sources of `build/debug`, `build/release` and `build/lint` are in `/tmp/claude-502/p341-T01/deps`, and files there were missing on 2026-12-30, probably removed by the cleaning of temporary folders. A new test folder makes CMake configure again, and that failed. `cmake --preset debug` and `cmake --preset release` downloaded the pinned versions again and both configure now. The ship step did the same for `build/lint`.

## Acceptance checks

- [x] [test] each trigger that Bolt and Mast use, once true and once false.
  - Command: `ctest --preset debug -L T30-bot-skill-and-weapon-use`, the cases `trigger:` and `aim:`.
- [x] [test] The skill-use chance of each difficulty over 10,000 seeded draws, ±2 percentage points.
  - Command: the same command, the case `chance: 10000 draws`.
- [x] [test] The signature weapon inside its range, the base weapon outside it or without ammunition.
  - Command: the same command, the cases `choice:`.
- [x] [test] A skill row without a trigger fails a test.
  - Command: the same command, the case `trigger: every skill row has a trigger and a threshold`.
- [x] [test] A skill use is heard inside 600 units and not outside.
  - Command: the same command, the case `hearing:`.
- [x] [test] A bot at low health retreats to a living Mast on its team, and not with Bolt only.
  - Command: the same command, the cases `retreat:`.
- [x] [test] `slow`, the smoke test of milestone 5: the match test of T23 with Bolt and Mast on both teams, in which a bot uses every skill of Bolt and Mast at least once.
  - Command: `ctest --preset release -L T30-bot-skill-and-weapon-use`, the case `smoke:`.

`plan.md` adds three `[manual]` checks:

- [x] M1: the new columns equal PLAN.
  - Command: `grep -nE '^\| (Dash|Slow field|Guard|Float|Shove|Mend|[1-5]  ) |botRangeMin' docs/PLAN.md` beside the tables in `src/sim/skill.cpp`, `src/sim/weapon.cpp` and `src/bots/gunner.cpp`.
  - Pass: no trigger, threshold, range or chance differs.
- [x] M2: the tick time.
  - Command: `ctest --preset timing -L T23-headless-matches`.
  - Pass: the 99 % tick time is at most 1.0 ms.
- [ ] M3: a debug build runs a match with no OpenGL error. Run by `tools/night.py`.
  - Command: `build/debug/project341 --seed 1 --ticks 1250`.
  - Pass: exit code 0, and no log line contains `GL error`.

## Results

Run on the development Mac on 2026-12-30, in a night run, before the commit of the code. Windows not verified.

- The tests of the ticket: `100% tests passed out of 52` in debug, which is 51 cases and the build check. The release run adds the slow case.
- All tests: `ctest --preset debug` gave `100% tests passed out of 745`, `ctest --preset release` gave `100% tests passed out of 755`. This includes the 20 matches of T22 and the match tests of T23, T24 and T26. No rule and no value changed for it.
- `format-check` and the `lint` build: exit 0. No compiler warning.
- The smoke test, in release:

| Seed | Kills | Stuck | Weapon switches | Dash | Slow field | Guard | Float | Shove | Mend |
|---|---|---|---|---|---|---|---|---|---|
| 1 | 72 | 5 | 117 | 14 | 23 | 9 | 74 | 5 | 47 |
| 2 | 79 | 2 | 132 | 18 | 25 | 15 | 80 | 11 | 51 |
| 3 | 82 | 2 | 130 | 20 | 20 | 19 | 72 | 7 | 41 |

- M1: no value differs.
- M2: `tick_ms_p99=0.357`.
- `build/release/project341 --headless --ticks 75000 --seed 1`: `hash=2e8440620867ca46 winners=a rounds_a=8 rounds_b=4 kills_a=45 kills_b=29 stuck=6 invalid=0`. The result differs from T29, because the bots now use skills and signature weapons.
- `git diff 94e1daa -- tests/acceptance/T30-bot-skill-and-weapon-use/` printed nothing, and `git status --porcelain` of that folder printed nothing.
- Locked tests of older tickets: T21 (commit 2bd04a5) and T22 (commit 07ae105) changed in the step "unlock", before the code. Decision 541 has the reason. The code step changed none.
- `tests/gunner_test.cpp` has one new case: the strafe keeps its direction in the world while a skill turns the view. No acceptance test covers it.
- `tests/skill_use_test.cpp` is new, from the code review. It has five cases: the way of an `aim_point` skill (decision 547), `engage` with a nearer enemy under `t1` (532), the time of a second waiting skill (546), and a bot whose aim point is right below or right above it (two cases).
- The code review found that a bot used Slow field at a wall when the group was behind it. In the first version 51 of 108 uses in the seeds 1, 2 and 3 were more than the radius away from the group. After the fix it is 0 of 68.
- The dependency sources of `build/lint` were missing. `cmake --preset lint` downloaded the pinned versions again. No dependency changed.
- **Not verified:** how sensible the skill use looks in play. T31 judges it.
- **Open for the owner:** Float does nothing for a bot that stays on the ground (decision 539). A bot in a fight retreats only at health 13 or less (decision 540).
- Decisions 526 to 547 are in `docs/DECISIONS.md`. All were night choices. The owner accepted them on 2026-12-31 (decision 665).
- The code: `src/bots/skill_use.h`, `src/bots/skill_use.cpp` and `tests/skill_use_test.cpp` are new. Changed: `skill` and `weapon` in `src/sim`, `bot`, `gunner` and `perception.h` in `src/bots`, `src/CMakeLists.txt`, `tests/gunner_test.cpp`, `tests/CMakeLists.txt` and `docs/BUILDING.md`.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
