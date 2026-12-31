# T36 Draft

Status: done
Depends on: T35
Read: PLAN sections 11, 14, 15

## Do

the draft functions `draftStart`, `draftTurn`, `draftBotChoice`, `draftApply` and `draftCharacters`, the bot captain, the full draft inside `autoDraft`.

## Test scenarios

Folder: tests/acceptance/T36-draft/
Run: `ctest --preset debug -L T36-draft`, and `ctest --preset release -L T36-draft`

"Today" is the state before the code of this ticket.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| order: one ban each and then picks 1 2 2 2 2 1 cut at the team size (table: 5 team sizes and both coin results) | A1 | does not compile. Then `the team never goes first` | step 2 |
| order: other numbers of bans and values outside the limits (table: 9 rows and both coin results) | R2 | does not compile. Then `the team never goes first` | step 2 |
| apply: only a free character of the roster is accepted (table: 9 drafts and both coin results) | A2 | does not compile. Then `the team never goes first` | step 2 |
| apply: a choice joins the bans or the picks of its team and changes nothing else (both coin results) | R3 | does not compile. Then `the team never goes first` | step 2 |
| captain: each free character has the share of its weight (table: 4 drafts and 10000 seeds) | A3 | does not compile. Then `REQUIRE(outside == 0)` | step 3 |
| captain: the coin is fair and each turn has its own random number (10000 seeds) | R1 | does not compile. Then `REQUIRE(next.has_value())` | step 3 |
| captain: a finished draft and a draft with no free character give no character | Interface | does not compile. Then `REQUIRE(draftTurn(start).action == DraftAction::Ban)` | step 3 |
| result: the character of each slot (table: 5 team sizes and each character of the human and both coin results) | A5 | does not compile. Then `the team never goes first` | step 3 |
| auto-draft: the full roster gives bans and no character twice (5 team sizes and 1000 seeds) | A6 | does not compile. Then `CHECK(incomplete == 0)` | step 4 |
| auto-draft: it is the draft in which the bot captain makes every choice (5 team sizes and 100 seeds) | PLAN 15, Auto-draft | does not compile. Then `REQUIRE(next.has_value())` | step 4 |
| auto-draft: equal seeds give equal drafts and different seeds do not (table: a full roster and a small one and a draft with given choices) | A4 | does not compile. Then `REQUIRE(next.has_value())` in the third row | step 4 |
| auto-draft: one row fewer than a full draft needs gives no bans and allows duplicates (table: 5 team sizes and 3 numbers of bans) | R4, with `turnCount` 0 and the slots of `draftCharacters` for a small roster | does not compile. Then `CHECK(duplicates == 0)` | step 4 |
| auto-draft: weights of 0 do not block it (table: no row with a weight and one row with one) (10000 seeds) | R5 | does not compile. Then `REQUIRE(incomplete == 0)` | step 4 |
| match: 10 different characters from the full draft and a list for one team changes nothing for the other (5 seeds) | R6 | does not compile. Then `CHECK(textOf(bots) == textOf(slots))` | step 4. The plan runs it at step 6 |

Not tested:

- R7 and R8: the test programs of T22, T23, T24 and T26.
- That `Match` calls `draftCharacters`. With `kNone` its result equals the picks in pick order, so no caller can see the difference.
- Windows.

- That the small-roster picks of a seed stay those of today. R7 does not prove it: T24 and T26 also pass when the draws move by one. PLAN has no such rule, and `plan.md` forbids a test with the exact picks of a seed.

**Proof with a reference**

The night review wrote a reference `draft.h` and `draft.cpp` in the temporary folder, outside the repo. Nothing under `src/` changed.

- Right code: 14 of 14 tests pass, in debug with ASan and UBSan and in release. The test files compile with the debug flags of the project and no warning.
- Wrong code: each of 22 variants with one mistake fails at least one test. `night-test-review.md` lists them.

A Python copy of the generator checked the limits of the shares, with stream 13, draw 0 for the coin and draw k + 1 for turn k:

| Share | Largest error | Limit |
| --- | --- | --- |
| each character, 4 drafts (A3) | 0.53 points | 2 |
| team A goes first (R1) | 0.26 points | 2 |
| each row and turn, for each coin result (R1) | 1.72 points | 3 |
| two turns that agree (R1) | 1.07 points | 2 |
| the first ban with weights of 0, and the second ban after the heavy row (R5) | 0.66 points | 2 |

## Acceptance checks

- [x] [test] the order of turns for `teamSize` 1 to 5.
- [x] [test] A banned or taken character is an error.
- [x] [test] Over 10,000 seeded bot choices, each character's share follows its weight, ±2 percentage points.
- [x] [test] Equal seeds give equal drafts.
- [x] [test] A finished draft gives the character of each slot in the order of section 15, with the human's chosen character in slot 0.
- [x] [test] With the full roster, the auto-draft bans and never gives one character twice.

## Results

- `ctest --preset debug -L T36-draft` and `ctest --preset release -L T36-draft`: `100% tests passed out of 15`, the 14 tests of the table and the build test.
- **RULE CHANGE, accepted by the owner on 2026-12-31 (decisions 582 and 665).** With ten different characters, the smoke test of T23 failed: 22 stuck events for seed 3, and the limit is 20. Most of these events were bots that turned round and were not blocked. A bot that was 32 units away and is back only because its destination moved is no longer stuck. The seeds 1, 2 and 3 count 2, 8 and 4 events now, and 11, 19 and 22 with the old rule. The limit did not change, but the rule also defines what the check counts, so please review it.
- Rules of the plan: `ctest --preset release -L "T24-spectating-and-team-display|T26-characters-and-loadout"` gave `100% tests passed out of 56`. The tests of T22 and T23 pass in the full release run. The match test of T22 prints `team A won 20 of 20 matches`. The smoke test of T23 passes with 0 of 982, 1 of 1,052 and 0 of 967 trips over 15 s for the seeds 1, 2 and 3.
- `./build/release/project341 --headless --ticks 75000 --seed 1`: exit code 0, `invalid=0`, `stuck=2`, `tick_ms_p99=0.37`, `rounds_a=8`, `rounds_b=4`, `kills_a=47`, `kills_b=29`.
- All tests: `ctest --preset debug` gave `100% tests passed out of 965`, `ctest --preset release` gave `100% tests passed out of 984`. Both builds have no compiler warning. `format-check` and the `lint` build are clean.
- `git diff 4883104 -- tests/acceptance/T36-draft/` printed nothing, and `git status --porcelain` of that folder printed nothing. No locked test of an older ticket changed.
- `tests/path_follower_test.cpp` changed with the stuck rule: four new cases. No older case changed. The code review narrowed the rule of the ship step, which missed bots that were really blocked (decision 582).
- Windows not verified. Another compiler can give other stuck counts, because the matches are chaotic. The highest count of the seeds 1 to 12 is 8.
- Decisions 574 to 583 are in `docs/DECISIONS.md`. All were night choices. The owner accepted them on 2026-12-31 (decision 665).
- Commit: `tools/night.py` makes it after this step.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
