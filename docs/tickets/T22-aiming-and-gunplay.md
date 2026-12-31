# T22 Aiming and gunplay

Status: done
Depends on: T13, T21
Read: PLAN sections 5, 8, 9, 11

## Do

turn limits, aim error, reaction time, head aim, recoil compensation, bursts, stopping to shoot, the reload rule, strafing, the bots wired into the game with the difficulty of each team passed to its `BotTeam`, the headless loop for one match that its match test uses.

## Test scenarios

Folder: tests/acceptance/T22-aiming-and-gunplay/
Run: `ctest --preset debug -L T22-aiming-and-gunplay`, and `ctest --preset release -L T22-aiming-and-gunplay` for the `slow` cases

Tests commit: `142ef39`. The column "Today" is the result before the code. The column "Green at" is the step that the plan names.

Status on 2026-12-29: ten files are in the folder: `gunfight.h`, eight test files and the fixture map `maps/field.map`. They are committed as `142ef39` and locked. The set has 43 cases, 42 of them in `debug`. More than ten tests is right here: `CLAUDE.md` step 3 declines a cut. The 37 worries are `w1` to `w37` in the order of the worry line in `plan.md`.

Today, `cmake --build --preset debug --target T22-aiming-and-gunplay` and then `ctest --preset debug -L T22-aiming-and-gunplay`, run twice with the same result: `T22-aiming-and-gunplay.build` fails, 1 failed out of 1. The only compiler error of each of the eight source files is `fatal error: 'bots/gunner.h' file not found`. `plan.md` names that header. `git status` shows the new folder and nothing else.

The "Today" column comes from a second program outside the repo, as for T21: the test files, compiled with the debug flags (`-Werror`, AddressSanitizer, UBSan) against a copy of `src/` with the Interface of `plan.md` and empty bodies. It compiled with no warning, also with the release flags. Two runs gave the same count: 39 cases fail on an assertion and 2 pass, no sanitizer report, 17 s in total. The slow case fails too: no match has a winner. The night test review then built a version with the real rules outside the repo: see "Night test review" below. The counts and the line numbers of the "Today" column are from before that review, which added one case and moved some lines.

The two cases that pass were checked in that copy. "match: a solo match has no bot" fails when `Match::start` ignores `solo`. "belief: a sound of a crouched enemy gives no crouch" fails when `Perception::hear` sets `crouched`. No file under `src/` of the repo was changed.

The fixtures were checked with a third program: the same tests with `REQUIRE` replaced by `CHECK`, once with an empty difficulty table and once with the values of PLAN 9. No assertion about the world failed in the end: each enemy is visible or hidden where the row needs it, each sound is heard and not seen, each phase and each round start comes. This run found one wrong fixture, now fixed: see reading 2.

Facts from scripted input on today's simulation (no T22 code):

- A player that strafes around its enemy for 20 s on the field, with 20 seeds, never loses sight of it. The same holds on the high floors of R10. A flip 64 units before the edge keeps it on the floor.
- A reload shows 250 states with a running timer. Shots with fire held come every 12 ticks.
- A player at full speed needs 28 ticks without a command to get to speed 80.
- 1500 ticks of ten T21 bots on `arena01` take 9 s in debug, so the R13 case takes about 45 s or more in debug. The plan has the signal "a case above 60 s".

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| difficulty: each row is harder than the row before it | table of PLAN 9, w33, w36 | fails: `aim_test.cpp:54` to `:64` the rows are empty | step 2 |
| aim error: the draws are normal on each axis with the deviation of the difficulty (5 difficulties, 5 seeds) | R3, w20, w21 | fails: `aim_test.cpp:78` the deviation is 0 | step 2 |
| head aim: the share of the draws is the share of the difficulty (5 difficulties, 5 seeds) | R4 | fails: `aim_test.cpp:179` no draw | step 2 |
| refusal: a difficulty outside 1 to 5 gives the nearest row | R16 | fails: `refusal_test.cpp:111` row 1 equals row 5 | step 2 |
| reaction: it starts at the first sight and again after kSightGapTicks without sight (5 subcases) | R1, owner answer 1, w4, w5, w7, w8 | fails: `gunfight.h:274` no target after the reaction | step 3 |
| target: the enemy of the fight comes first and then the nearest one that is ready (table: 9 rows) | R8 | fails: `target_test.cpp:64` no target in 7 rows. The two rows with no target pass with the empty bodies | step 3 |
| target: the enemy of the goal Fight stays the target until the next decision | R8 | fails: `target_test.cpp:81` no target | step 3 |
| aim error: it moves in equal steps for kAimErrorTicks calls and then to a new draw | R3, w21 | fails: `gunfight.h:274` no target | step 3 |
| recoil: the wanted view leaves out the share of the difficulty on both axes (5 difficulties) | R5, w19 | fails: `gunfight.h:274` no target | step 3 |
| belief: a sound of a crouched enemy gives no crouch | guard, Interface of `Belief` | passes, fails when `Perception::hear` sets `crouched` | step 3, then always |
| turn: a view turns the short way by at most the turn speed of the difficulty (4 rows, 5 difficulties) | A1, w1, w2 | fails: `view_test.cpp:115` no turn | step 4 (the row "a sound behind the bot" needs the idle view) |
| view: with no visible enemy the bot looks at the newest remembered position (4 rows and 2 subcases) | R2 line 2, the rule for a point under 1 unit away, w26 | fails: `view_test.cpp:45` the view did not turn | step 4 |
| view: a bot that walks with no belief looks where it walks and walks straight | R2 line 3, w26, w27 | fails: `view_test.cpp:213` the view never settles | step 4 |
| view: the escort that stands looks where the human looks | R2 line 4, w26, w28 | fails: `view_test.cpp:45` | step 4 |
| view: a bot that stands on its post looks at the target of its lane | R2 line 5, `laneTarget`, w26, w29 | fails: `view_test.cpp:254` no lane target | step 4 |
| view: a bot that stands with nothing to look at keeps its view (2 rows) | R2 line 6 | fails: `view_test.cpp:308` the contrast, a sound behind the bot, gives no turn | step 4 |
| reaction: a bot does not turn or fire before its reaction ends and fires after it (5 difficulties) | A2, w3 to w6 | fails: `reaction_test.cpp:48` the reaction is 0 ticks | step 5 |
| reload: a bot reloads an empty magazine or one under half with no visible enemy (table: 11 rows) | A4, w12, w13 | fails: `gunfight.h:274` no target | step 5 |
| reload: a bot holds no fire and no reload key while its reload runs | A4 | fails: `gunfight.h:274` no target | step 5 |
| burst: each burst has the shots of the difficulty and a pause of kBurstPauseTicks (5 difficulties) | R6, owner answer 3, w14 to w17 | fails: `gunfight.h:274` no target | step 5 |
| burst: a gap of kBurstPauseTicks without a shot ends a burst | R6, night choice 8 | fails: `fire_test.cpp:242` the burst has 0 shots | step 5 |
| burst: a change of the target does not end a burst | R6, night choice 8 | not run with empty bodies. Fails in the review when a new target ends the burst | step 5 |
| fire: the bot holds fire only within kFireAngle of its aim point (5 difficulties) | R7, owner answer 4 | fails: `gunfight.h:274` no target | step 5 |
| aim: the wanted view is the head or the body plus the error minus the recoil part (standing and crouched, 5 difficulties) | R4, w18, w19 | fails: `gunfight.h:274` no target | step 5 |
| refusal: a bot with no living player gives no movement and no button (table: 5 rows) | R16 | fails: `refusal_test.cpp:102` the contrast never fires; `:77` the last player did not fire while it lived | step 5 |
| refusal: a bot holds no fire in Freeze and in RoundEnd | R16 | fails: `refusal_test.cpp:134` the reaction is 0 ticks | step 5 |
| fire: a bot with the base weapon stops and fires only at kSpreadSpeedMin or under (5 difficulties) | A3, w9 to w11 | fails: `fire_test.cpp:64` no target | step 6 |
| target: a bot with the goal Zone stands and fires at a visible enemy | R8, night choice 1 | fails: `target_test.cpp:131` to `:135` the bot walks into the zone, no target, no shot | step 6 |
| refusal: plan with no belief gives Goal and no target and act gives no fire | R16 | fails: `refusal_test.cpp:127`, `:128` the contrast has no `Stand` and no target | step 6 |
| footwork: a bot stands while it shoots and in the pauses and strafes in a reload | R9, owner answer 5 | fails: `footwork_test.cpp:42` no target | step 6 |
| footwork: a strafe keeps a direction for kStrafeMinTicks to kStrafeMaxTicks calls | R9, w22 | fails: `footwork_test.cpp:42` no target | step 6 |
| footwork: a reload with no visible enemy gives no strafe | R9 | fails: `footwork_test.cpp:132` no reload | step 6 |
| footwork: a bot never strafes toward a drop and stays on its floor (table: 4 rows) | R10, w23, w24 | fails: `footwork_test.cpp:42` no target | step 6 |
| footwork: a weapon at kStopSpreadMove fires while it strafes and one above it stands (2 subcases) | R11, w22, w25 | fails: `footwork_test.cpp:216` no target | step 6 |
| footwork: plan gives Goal or Stand or Strafe by the fight and the reload and the row (table: 10 rows) | R9, R11, night choice 12 | fails: `footwork_test.cpp:294` no target | step 6 |
| footwork: a bot in a fight steps out of the way of the human (2 rows) | R12, decision 394 | fails: `footwork_test.cpp:42` no target | step 6 |
| match: with a human the bots walk and slot 0 moves by its command only | R14, w33, w37 | fails: `match_test.cpp:111` to `:114` no team, `:125` no bot moves, `:137` nor does the escort | step 7 |
| match: with no human slot 0 is a bot and the command is not read | R14, w32, w33, w35 | fails: `match_test.cpp:156` no bot moves, `:158` the command is read | step 7 |
| match: a solo match has no bot | R14, decision 118, guard | passes, fails when `Match::start` ignores `solo` | always |
| headless: runHeadlessMatch stops after maxTicks and repeats with one seed | R15, w35, w37 | fails: `match_test.cpp:201` no tick | step 7 |
| headless: runHeadlessMatch stops at the end of the match and names the winner | R15 | fails: `match_test.cpp:230` the match did not end | step 7 |
| match: ten bots on arena01 press no button but fire and jump and reload | R13 | fails: `match_test.cpp:262` no fire | step 7 |
| match: difficulty 5 wins at least 18 of 20 matches against difficulty 1 (`slow`) | A5, w30 to w34 | fails: `match_test.cpp:284` no match has a winner | step 7, or step 8 |

Not tested:

- A2, the values 600, 450, 320, 230 and 160 ms. They are **[tune]**, and PLAN 11 and w36 allow no literal for them. The review compares `difficultyRow` with the table of PLAN 9, for every column.
- `HeadlessResult::valid` false: no public call puts a `Match` into an invalid state.
- View line 3, "a call of travel without a movement command keeps the view": it needs a map with a drop or a jump pad on the way. The review of the code checks it.
- "All seeds are the match seed" for the ten bots: a `Bot` seed that ignores the match seed is not seen, because the teams still differ by seed.
- R17: the other test programs, run at plan step 9. R18 is `[manual]`.
- "The aim reads no enemy from `WorldState`" (plan, Risks): the review checks it.
- The time of A5: the code does not exist.
- Windows.

### What the tests fix beyond the words of plan.md

1. A1 also asserts that each turn has the size of the smaller of the limit and the way to `wantedView()`, and that it leads straight to that view. All sizes are measured from the view of the player in the state.
2. A3 uses a bot with half health and an enemy in the unlocked zone. With the goal `Fight`, the bot stops inside its reaction (T21) and stands when it gets its target, so the test could not fail. With the goal `Zone` it still walks at full speed then. So A3 needs `Stand` and is green at step 6, not at step 5.
3. A4 reads the command on 31 calls with the commands dropped. It has five rows more than the plan: a remembered enemy with a magazine under half and at half, one shot, a full magazine, and a reload with no enemy. A second case plays a whole reload and wants one key press and `reloadTicks` states with a running timer.
4. R6 has an upper limit for the pause: `kBurstPauseTicks` plus one fire interval. The rule fires as soon as the pause is over and the view is inside `kFireAngle`, and at 256 units the turn from the body to the head takes a few ticks.
5. R7 also wants fire on the first call inside `kFireAngle`: the bot stands with a full magazine and no pause then.
6. R3 allows the first call to hold the first draw or the first step from it. Each later period has exactly `kAimErrorTicks` calls with a target. The draws use the generator exactly twice for an error and once for the head aim, as the Interface says.
7. R4 checks the formula of `wantedView()` on every call of an 8 s fight, with the recoil of real shots.
8. R9 and R11 want at least five whole strafe runs that do not all last equally long.
9. R10 allows no command toward an edge that is inside the look-ahead, also when the code traces the box of the player and not a ray.
10. R14 lets the human stand for 3 s and then walk to the zone with a `PathFollower`. The escort has to leave its spawn point only then: it holds inside `kEscortDistance`.
11. R15 also runs one match in two calls and compares its hash with the run in one call.
12. The match tests of R14 and R15 use `maps/field.map`, the field of T21 with five spawn points per side. `Match::start` gets the ticket folder as its asset folder. Only R13 and A5 use `arena01`, as the plan says.
13. A5 ends a match after 20 rounds. A match with no winner fails for its seed.

### Night test review (2026-12-29)

A throwaway version with the rules of `plan.md` was built outside the repo, only to run these tests. 41 of the 42 `debug` cases are green with it, and so are the changed T08 and T21 cases. Details: `night-test-review.md`.

**A5 and the last check of R13 cannot pass with the goal scores of PLAN 9.** On `arena01` no bot meets an enemy, so nobody fires. The cause is T21 behaviour, not the aim and not these tests: `LanePost` is the current goal and scores 0.5 x 1.15 = 0.575, the unlocked zone scores 0.5, and `LanePost` ends only at the first contact. All ten bots stay on their posts. All 20 matches of A5 end with no winner. The three constants of plan step 8 cannot change that. Do not look for the fault in the aim code, and do not weaken A5 or R13. `night-test-review.md` has the evidence and two remedies.

Changed by the review:

14. The walk case (R2 line 3) uses the escort of a dead human, which has no lane. Before, the bot had lane 1, whose target is the zone. So it looked along its way before it walked, the case failed with right code, and it could not see a missing line 3.
15. A remembered position 0.5 units away keeps the view, and one 2 units away turns it.
16. A change of the target inside a burst does not start a new burst.
17. The case with the shots and the reload of R9 also wants no button but fire and reload, and `weapon` 0.

## Acceptance checks

- [x] [test] the turn speed never exceeds the limit of the difficulty.
  - Command: `ctest --preset debug -L T22-aiming-and-gunplay`.
- [x] [test] A bot does not fire before its reaction time.
  - Command: `ctest --preset debug -L T22-aiming-and-gunplay`.
- [x] [test] A bot with the base weapon fires only at speed 80 or under.
  - Command: `ctest --preset debug -L T22-aiming-and-gunplay`.
- [x] [test] The reload rule.
  - Command: `ctest --preset debug -L T22-aiming-and-gunplay`.
- [x] [test] `slow`: in 20 headless matches with seeds 1 to 20, `roundsToWin` 4, difficulty 5 for team A and difficulty 1 for team B, team A wins at least 18.
  - Command: `ctest --preset release -L T22-aiming-and-gunplay`. Team A won 20 of 20 matches.

## Results

Run on the development Mac on 2026-12-29, in a night run, before the commit of the code. Windows not verified.

- The match test (A5): `ctest --preset release` printed `team A won 20 of 20 matches`. The case took 44 s. `kSightGapTicks`, `kBurstPauseTicks` and `kFireAngle` kept the values of the owner answers.
- The tests of T22: `ctest --preset debug -L T22-aiming-and-gunplay` gave `100% tests passed out of 43`: 42 cases and the build of the program. The full release run has all 43 cases and passed.
- All tests: `ctest --preset debug` gave `100% tests passed out of 492`, `ctest --preset release` gave `100% tests passed out of 499`. Both include the changed cases of T08 and T21. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- `git diff 142ef39 -- tests/acceptance/T22-aiming-and-gunplay/` printed nothing, and `git status --porcelain` of that folder printed nothing.
- `./build/debug/project341 --ticks 1250` did not run: the sandbox of the session has no display ("SDL does not start"). So nobody has seen the bots in the window yet.
- Windows not verified. The workflow has a new line that prints the count of the match test (decision 420), and it has not run.
- The first run of the same day stopped with two red cases, A5 (`team A won 0 of 20 matches`) and the fight check of R13. All bots stayed on their lane posts after the zone unlock. The owner answer in decision 424 ends the lane post at the unlock. `tests/bot_test.cpp` has a new case for it, and that case fails without the change.
- The code: `src/bots/gunner.h` and `.cpp` are new. Changed: `bot`, `bot_team`, `path_follower` and `perception` in `src/bots`, and `src/app/match.h` and `.cpp`.
- Decisions 398 to 428 are in `docs/DECISIONS.md`. 406 to 421, 427 and 428 were night choices. The owner accepted them on 2026-12-31 (decision 665).
- The code review of the same night changed the code: a bot searches a new path after a fight moved it (decision 427), and the names `level` and `kLevels` are now `difficulty` names. `tests/gunner_test.cpp` is new: a strafe goes down one step, and a reload with a stale goal `Fight` gives no strafe. `tests/path_follower_test.cpp` has a case for the new search. Each of the three cases fails when its rule is removed. The results above are from the runs after these changes.
