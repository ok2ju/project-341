# T21 Decisions and round plan

Status: done
Depends on: T19, T20
Read: PLAN sections 7, 8, 9

## Do

goal scoring, the round plan, lane posts, claimed positions, the escort, the goal and the team data that tests can read.

## Test scenarios

Folder: tests/acceptance/T21-decisions-and-round-plan/
Run: `ctest --preset debug -L T21-decisions-and-round-plan`

Tests commit: `403780e`. The column "Today" is the result with only the interface declared, before the code. The column "Green at" is the step that the plan names. All cases went green in one build. `w1` to `w36` are the worries in the order of the worry line of the plan.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| goal: each goal row wins by its score and gives its target and slot (table: 10 rows) | A1, decision 134, w1 to w10, w36 | fails: `decide.h:434` the kind is `Hold` in the 9 rows that want another kind, `:437` the target is zero in the Hold row; `goal_test.cpp:201` the LanePost row has no lane | step 3 |
| goal: the factor of the current goal keeps Chase against the unlocked zone (2 subcases) | A2, decision 23, owner answer 5, w11 to w14 | fails: `decide.h:434` the goal is not `Chase` at the first decision, and not `Zone` in the contrast | step 3 |
| decision: a goal changes only in the decision call of its slot | R1, owner answer 4, w1 | fails: `rule_test.cpp:163` no goal change in 93 calls | step 3 |
| contact: the first contact ends the lane post until the next round start (table: 3 rows) | R2, owner answer 6 | fails: `rule_test.cpp:202` no post, so no LanePost before the contact | step 3 |
| help: a bot helps a living teammate in a fight inside kHelpSeconds through a wall (table: 3 rows) | R7, decisions 365 and 372, w7, w8, w33 | fails: `decide.h:434` no `Help` in the near row; `:437` the Hold target is zero in the two other rows | step 3 |
| target: a lane with no target has no post and a field with no zone gives no Zone goal (2 subcases) | R8, owner answer 8, decision 112 | fails: `rule_test.cpp:293` no lane | step 3 |
| plan: every row of the round plan places exactly the bots that it names (table: 1 to 5 bots, 4 seeds, 220 round starts each) | A3, decision 134, w15 to w19 | fails: `plan_test.cpp:92` `roundPlanRows` is empty | step 2 |
| plan: equal seeds give equal plans and another seed or another team gives another | A6, owner answer 10, w28, w29 | fails: `plan_test.cpp:154` `roundPlanRows(3)` is empty | step 2 |
| post: the post of a lane lies at kPostFraction of the path from spawn index 0 | R3, decision 112, w31, w32 | fails: `plan_test.cpp:236` no lane | step 2 |
| plan: a round start draws the plan and no other call changes it (table: 3 rows, 21 round starts each) | R6, decision 129, w30 | fails: `plan_test.cpp:306` no row after a round start, `:308` no change. "No change in another call" passes with the empty bodies | step 2 |
| claim: claimNear gives the nearest free node and a round start clears the claims | R4, owner answers 1 and 7, choice 11, w21 | fails: `claim_test.cpp:146` the first claim is -1, and 16 lines more | step 2 |
| claim: five bots with goal Zone claim five nodes that are kClaimSpacing apart | A4, owner answer 7, w20 to w22 | fails: `claim_test.cpp:109` no bot moves, `:110` no loop with two claims, `:115` 0 claims at the end, `decide.h:434` no `Zone` goal | step 4 |
| escort: the escort follows the human and holds inside kEscortDistance (2 subcases) | A5, owner answers 2, 3 and 9, w23 to w27 | fails: `escort_test.cpp:110` `escortSlot()` is -1 | step 4 |
| escort: the lowest bot slot of the team of the human is the escort and has no lane (2 subcases) | R5, owner answer 9, w19 | fails: `escort_test.cpp:169`, `:170`, `:175`, `:179` no human, no escort, no row; `decide.h:434` no `Follow` | step 2 for the plan lines, step 4 for the goals |
| command: a bot walks to its claimed node and turns its view and stands for Fight and Hold (3 subcases; "keeps its view" before decision 422) | R9, owner answer 2, w26, w27 | fails: `command_test.cpp:65` no post in the LanePost subcase. The Fight subcase stops at "the goal is LanePost", the Hold subcase at the target | step 4 |
| repeat: two teams with equal seeds and equal calls show equal goals and claims | R10 | fails: `command_test.cpp:186` to `:188` the run shows only `Hold`, no claim and no movement. The equal goals pass with the empty bodies | step 4 |
| refusal: a bot with no player holds and gives no movement and does not fail (table: 5 rows) | R11 | fails: `refusal_test.cpp:105` the contrast, the bot of slot 0, has no `Zone` goal; `:83` the dead player had no `Zone` goal while it lived. The four other rows pass with the empty bodies | step 5 |
| refusal: an empty NavGraph gives no Help and no claim and no post and no movement (3 subcases) | R11 | fails: `decide.h:434` the contrast with a graph has no `Help`; `:437` the Hold target is zero; `refusal_test.cpp:148` no lane | step 5 |
| refusal: a team gives no lane and no claim and no post to a slot that it does not place | R11, choice 15 | fails: `refusal_test.cpp:175` to `:179` the contrast, slot 0, has no lane, post or claim; `:204` no row for the team with a human of the other team | step 2 |

Not tested:

- R12 — the other test programs, run by `ctest --preset debug` and `ctest --preset release` at plan step 6.
- "Decisions read no enemy from `WorldState`" (plan, Risks) — the review checks it. The Chase row asserts one part: the target is the belief position, and the enemy stands elsewhere.
- "`Follow` moves on every call above the distance" — the plan gives the result (inside the distance within 10 s), and the test asserts that.
- The goal of a bot with an empty graph on a field with a zone. The Interface names no rule for it.
- w35 — no test uses `arena01`.

What the tests fix beyond the words of the plan:

1. **A4, the end of the run. This differs from plan.md.** The plan says "no two bots are nearer than `kClaimSpacing`". A bot that has reached its node stands up to `kPathArriveDistance` from it (T19), and in a probe before the T21 code, five path followers that walked to five nodes 64 units apart came to rest with the nearest two 54.76 units apart. The test asserts `kClaimSpacing - 2 × kPathArriveDistance` (34 units, more than the 30 of a player box). The line is `claim_test.cpp:122`. The claims themselves are checked against `kClaimSpacing` in every loop, as the plan says.
2. A6 also draws the rows itself by the generator rule of owner answer 10 (`pcg32Seed(seed, 11 + team)`, one `pcg32Unit` for each round start) and compares the lanes of the 20 rounds with them.
3. A goal is read in the decision call of the slot, which is tick `kDecisionTicks - slot` after the load, and not "after at least `kDecisionTicks` loops". Until that call the goal must be the `Hold` of the round start.
4. The zone rows of A1, A2, R1, A4 and the bot rows of R11 use a field on which spawn index 0 stands in a closed cell. Its path is empty, so no lane has a post, and `LanePost` scores for nobody. Without it a bot of lane 1 would have a post on every field with a zone.
5. A1 asserts the order of the `[tune]` scores first, from the constants, as A2 does.
6. Exact goals where the plan says "not": R5 wants `Zone` for the escort of a dead human, R7 wants `Hold` at the origin of the bot for the two rows with no help, R8 wants `Zone` or `Hold` for a bot with no post.
7. R2 counts every call from the decision after the contact to the end of the round: the goal is `LanePost` in none.
8. A5 checks every call: no movement while the human is inside `kEscortDistance`, and after each decision call the goal is `Follow` with the origin that the human has in that call. After the stop the escort must hold for 2 s.
9. R4 calls `claimNear` after the first round start. Its targets are off the grid, so each wanted node is the only nearest one, and the test compares node indexes with its own computation of the rule.
10. R9 also asserts that the claim is a node nearest to the post, that `stuckEvents()` is 0 on the free way, and that the view of the player is the same at the end.
11. R10 also compares the two world hashes and wants a goal other than `Hold`, a claim and a moving command in the run. So it is green at step 4, not at step 3.
12. R11: the refused bot also gives no movement and has no claim on every call. `claimNear` gives -1 and `release` does not fail for slot -1, slot 10 and a slot of the other team. `roundPlanRows(-1)` is empty.
13. R6: the row "the first tick after load" loads the world 21 times.
14. `decide.h` uses `nav::` helpers of T18 through the header of T19. The notes list the T19 header under Reuse, not the T18 one.

## Acceptance checks

- [x] [test] one test for each goal row except "Retreat to teammates", which T30 tests.
  - Command: `ctest --preset debug -L T21-decisions-and-round-plan`.
- [x] [test] The 1.15 factor keeps the current goal against a score up to 15 % higher.
  - Command: `ctest --preset debug -L T21-decisions-and-round-plan`.
- [x] [test] Every row of the round plan places exactly the bots it names.
  - Command: `ctest --preset debug -L T21-decisions-and-round-plan`.
- [x] [test] No two bots claim one position.
  - Command: `ctest --preset debug -L T21-decisions-and-round-plan`.
- [x] [test] The escort follows the human and holds within 256 units.
  - Command: `ctest --preset debug -L T21-decisions-and-round-plan`.
- [x] [test] Equal seeds give equal plans.
  - Command: `ctest --preset debug -L T21-decisions-and-round-plan`.

## Results

Run on the development Mac on 2026-12-29, before the commit of the code. Windows: CI run on pull request #41, see below.

- The tests of T21: `ctest --preset debug -L T21-decisions-and-round-plan` gave `100% tests passed out of 20`: the 19 cases and the build of the program. They passed in release too, as part of the full run.
- All tests: `ctest --preset debug` gave `100% tests passed out of 445`, `ctest --preset release` gave `100% tests passed out of 451`. Both include `T20-perception` and `check_includes`. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- `git diff 403780e -- tests/acceptance/T21-decisions-and-round-plan/` printed nothing, and `git status --porcelain` of that folder printed nothing.
- The code: `src/bots/bot.h` and `.cpp`, `src/bots/bot_team.h` and `.cpp`, `src/bots/path_follower.h` and `.cpp`. The new tests: `tests/bot_test.cpp` with its entry in `tests/CMakeLists.txt`, and three cases and one table row in `tests/path_follower_test.cpp`. The decisions 376 to 395 are in `docs/DECISIONS.md`.
- Changes from the plan of T21: a round start resets the `PathFollower` of the bot (decision 392), and `zoneCentre` is a new public name (decision 390). After the review, the escort walks to the nearest node that it can reach (decision 393), a standing bot yields to the human (decision 394), and `PathFollower` has the new function `stand` (decision 395). ADR 6.8 lists `stand`.
- No check covers these: "decisions read no enemy from `WorldState`", which the review checks, and the cost of a decision, which T23 measures.
- Windows CI: the run of pull request #41 on commit c8cf34a is green, `windows-debug` and `windows-release` (https://github.com/ok2ju/project-341/actions/runs/52512110759). It builds the program and runs the tests.
- Commit: c8cf34a on branch `T21-decisions-and-round-plan`, after the tests commit 403780e. Merged to `main` as 6c6acaa (#41).
