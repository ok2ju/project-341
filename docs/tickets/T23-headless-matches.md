# T23 Headless matches

Status: done
Depends on: T22
Read: PLAN sections 8, 9, 11

## Do

the headless command with the run over several matches, its report, a `slow` match test with 10 bots for 75,000 ticks on 3 seeds.

## Test scenarios

Folder: tests/acceptance/T23-headless-matches/
Run: `ctest --preset debug -L T23-headless-matches`, and `ctest --preset release -L T23-headless-matches` for the `slow` cases

Tests commit: `6bdb4e9`. The column "Today" is the result before the code. The column "Green at" is the step that the plan names. The plan, the notes and `night-test-review.md` are in `.scratch/T23-headless-matches/`.

Status on 2026-12-29: the folder has the helper `chain.h`, six test files and two fixture maps. They are committed as `6bdb4e9` and locked. The set has 16 cases: 13 in `debug`, 2 in the suite `slow`, 1 in the suite `timing`. `CLAUDE.md` step 3 declines a cut to ten.

Today, `cmake --build --preset debug --target T23-headless-matches` and then `ctest --preset debug -L T23-headless-matches`, run twice with the same result: `T23-headless-matches.build` fails, 1 failed out of 1. The first compiler error of five source files is `fatal error: 'app/headless.h' file not found`. The one of `flag_test.cpp:54` is `no member named 'headless' in 'p341::Options'`. `plan.md` names both. `format-check` is clean. No file under `src/` changed.

The "Today" column comes from a second program outside the repo, as for T21 and T22: the test files, compiled with the project warnings and `-Werror`, in debug with AddressSanitizer and UBSan and in release, against a copy of `src/` with the Interface of `plan.md` and empty bodies. There was no warning. Two runs gave the same counts: 13 of 13 debug cases fail, 3 of 3 `slow` and `timing` cases fail, no sanitizer report.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| options: --headless takes no value and stands at any place (table: 7 rows) | R4 | fails: `flag_test.cpp:52` `unknown flag --headless` | step 2 |
| options: --headless without --ticks or with --bots 0 or --screenshot is an error (table: 5 rows) | R4 | fails: `flag_test.cpp:71` the flag is unknown, `:87` the refusal is `unknown flag` | step 2 |
| options: a value after --headless is an error that names the value (3 lines) | R4 | fails: `flag_test.cpp:100` the message names `--headless` and not `5` | step 2 |
| report: the text has every key of PLAN 11 in order (table: 3 rows) | A2 | fails: `report_test.cpp:68` the text is empty | step 3 |
| report: percentile is the value at the nearest rank (table: 19 rows) | R5 | fails: `report_test.cpp:93` 0 in 16 rows | step 3 |
| run: no ticks give the hash of the start state and zeros | R2 | fails: `chain.h:151` `ok` is false | step 4 |
| run: a run that is shorter than a match has no winner and counts what happened | R2, R5 | fails: `chain.h:151` `ok` is false | step 4 |
| run: the next match starts at once with the seed raised by 1 and the counts add up | R1 | fails: `chain.h:151` `ok` is false | step 4 |
| run: a match counts as finished on the exact tick of its end | R1 | fails: `chain.h:151` `ok` is false | step 4 |
| run: each draw counts once and does not finish a match | R1 | fails: `chain.h:151` `ok` is false | step 4 |
| exit: a valid run returns 0 and writes the report only | R3 | fails: `exit_test.cpp:55` 0 lines and not 14 | step 4 |
| exit: an invalid state stops the run and returns 1 after the report | R3 | fails: `chain.h:151` `ok` is false | step 4 |
| exit: a match that does not start returns 1 and writes nothing | R3 | fails: `exit_test.cpp:108` no message, `:114` the exit code is 0, `:119` no `[error]` line | step 4 |
| run: the counts of many short matches with ten bots add up (`slow`) | R1 | fails: `chain.h:151` `ok` is false | step 4 |
| smoke: ten bots play 75000 ticks on arena01 and a second run repeats each seed (`slow`) | A1, prints for R7 | fails: `chain.h:151` `ok` is false | step 5 |
| timing: 99 percent of the ticks of ten bots on arena01 take 1.0 ms or less (`timing`, [manual]) | A3 | fails: `chain.h:151` `ok` is false | step 4 |

Not tested:

- A3 as a `[test]`: it is `[manual]`. The case is written, and it passes on its printed line `tick_ms_p99=`.
- R6 and R7: `[manual]` commands. R7 reads the lines that the smoke case prints.
- R8: the other test programs, at plan step 10.
- "Times the start of a match": no test sees whether a start is inside `tickMsMax`. A test of it would assert a time. The review of the code checks it.
- The three sidestep rules by name: the plan gives them to `tests/path_follower_test.cpp`, which is not locked.
- Windows.

### Proven by the test review

The review session of the same night wrote a reference implementation of the Interface outside the repo and combined it with the sidestep rules of the trial. All 16 cases pass with it in release, and the 13 debug cases pass with AddressSanitizer and UBSan. With the path follower of today, only the stuck limit of the smoke case fails (126, 107 and 75). Seventeen broken variants of the reference each fail a case. `night-test-review.md` has the list and the changes that the review made to the tests. Ship writes its own code from `plan.md` and does not copy the reference.

### Fixtures checked

A third program outside the repo had `REQUIRE` replaced by `CHECK` and ran every case to its end in release, with the path follower of today and with the one of `trial/path_follower.diff`. Every check that failed reads a result of `runHeadless`, `headlessMain`, `formatReport`, `percentile` or `parseArgs`. No check on a fixture failed.

| The test's own loop on `arena01`, seeds 1, 2, 3 | Today | With the trial rules |
| --- | --- | --- |
| Stuck events | 126, 107, 75 | 7, 1, 4 |
| Kills of both teams | 86, 90, 91 | 87, 85, 94 |
| Trips over 15 s | 6 of 809, 5 of 824, 4 of 939 | 0 of 813, 0 of 798, 0 of 887 |

The stuck events are those of `notes.md`, so the loop agrees with the probe of the plan step.

- The case with many short matches has 24 finished matches in 100,000 ticks. Both teams win some. It counts 156 stuck events today and 19 with the trial rules, and 74 to 116 or 90 to 91 kills.
- Times: the own loop of the smoke case takes 21 s in release for three seeds, so the whole case takes about 42 s. The longest debug cases are "the next match starts at once" and "the exact tick of its end": the part without `runHeadless` takes 2.8 s and 1.3 s, and with the reference implementation they take 5.5 s and 4.8 s. The draw case takes 3.2 s. All 13 debug cases take about 16 s.

### What the tests fix beyond the words of plan.md

1. R1 uses the test's own loop over `Match::tick` (`Chain` in `chain.h`), as A1 does, and not a chain of `runHeadlessMatch` calls. That function returns no draws. The case for the exact end uses `runHeadlessMatch` for the end tick, the winner and both hashes.
2. R1 ends its run at the first kill of the third match. So the match that did not end has a count to lose.
3. R1 also runs one tick more than a match. The hash is then the one of a new match with the next seed after one tick.
4. The case with many short matches is an extra one for R1. In the debug cases a finished match can have no stuck event, and one team can win every match. The case requires a win of both teams. It prints the stuck events and has no limit for them.
5. The draw case uses `apart.map`: two closed rooms and a zone out of reach. It reads the phase times from the default `MatchConfig` and stops in the middle of the second `RoundEnd`. So it counts two draws in a row, where `lastResult` does not change. With the neutral config the round would never end.
6. `apart.map` with two players per team is the map with too few spawn points. The other cases start the same map with one player per team.
7. R3 compares the first 11 lines of the output with `formatReport` of the test's own counts. The three times differ between two runs, so the test checks only their key and their two decimals.
8. R4: the refusals must not say `unknown flag`, and `--headless --ticks 100` must parse in the same case. Without that the case passed today for the wrong reason.
9. The debug matches use `field.map` of T22, two players per team, `roundsToWin` 1 and difficulty 5 against 1. A later change of that map changes these runs too.
10. A trip counts when its claim appears, also when the bot already stands at the node.
11. R3: a failed start writes exactly one `[error]` line, and the line holds the message. The test reads it through the buffer of `std::cerr`, where `core/log.cpp` writes.
12. R5: every run of the helper `runs::run` checks the order of the three times. One run alone can pass with a list that is not sorted.
13. A3: the timing case also compares the three times with the wall time of the whole run. Without this check a time in seconds passes the limit of 1.0.

## Acceptance checks

- [x] [test] `slow`, the smoke test of milestone 4: no invalid state; at least 20 kills in total and at least 5 rounds that gave a point per run; the stuck check of section 9 for 10 bots; equal seeds give equal hashes on the same build.
  - Command: `ctest --preset release -L T23-headless-matches`.
- [x] [test] The report has every key of section 11.
  - Command: `ctest --preset debug -L T23-headless-matches`.
- [x] [manual] 99% of ticks at or under 1.0 ms in the `timing` preset.
  - Command: `ctest --preset timing -L T23-headless-matches -V`.
  - Pass: the 99 % tick time is 1.0 ms or less.

## Results

Run on the development Mac on 2026-12-29, in a night run, before the commit of the code. Windows not verified. Every check ran again after the fixes of the code review, and the numbers are those of that run.

- The smoke test: the release run passed. Stuck events for the seeds 1, 2 and 3: 5, 2 and 4. The limit is under 20.
- Bots that move and never arrive (decision 429): 0 of 743, 0 of 816 and 0 of 890 trips took more than 15 s without an arrival, for the seeds 1, 2 and 3. Command: `grep "trips over 15 s" build/release/Testing/Temporary/LastTest.log`, right after the release run. The `timing` preset overwrites this file, so the lines are also in `.scratch/T23-headless-matches/checks/release-messages.log`.
- The tick time: `cmake --preset timing && cmake --build --preset timing && ctest --preset timing -L T23-headless-matches -V`, three times with nothing else running. It printed `tick_ms_p99=0.351`, `0.352` and `0.351`. The limit is 1.0.
- All tests: `ctest --preset debug` gave `100% tests passed out of 516`, `ctest --preset release` gave `100% tests passed out of 525`. Both ran with `-j 6`, side by side. They include 13 cases of T23 in debug and 15 in release. The match test of T22 still prints `team A won 20 of 20 matches`, and the crowd test of T19 counts 2, 1 and 0 stuck events. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- The program: `./build/release/project341 --headless --ticks 75000 --seed 1` gave exit code 0. stdout had the 14 lines of the report and nothing else, with `invalid=0`, `stuck=5` and `hash=e662484adc96ab52`. The log line of each match went to stderr. `./build/release/project341 --headless` wrote `[error] --headless needs the flag --ticks` and gave exit code 1. With `--headless --ticks 10 --seed 1` and stdout closed (`>&-`), it wrote `[error] the report cannot be written` and gave exit code 1. The headless path creates no window: `runApp` calls it before SDL video starts.
- `git diff 6bdb4e9 -- tests/acceptance/T23-headless-matches/` printed nothing, and `git status --porcelain` of that folder printed nothing.
- **RULE CHANGE, accepted by the owner on 2026-12-31 (decisions 431 and 665).** The sidestep of PLAN 9 has three new rules. With the old rule each run counts 67 to 126 stuck events. With the new rules the seeds 1 to 12 count at most 6. The limit did not change.
- Seven new cases of `tests/path_follower_test.cpp` cover the three rules. Ship removed or shifted parts of the rules in a copy, seven variants in all, and each variant failed a case. The code review found three parts that no case covered: the sidesteps in a row, the stuck event that frees the side, and the goal limit only at the last waypoint. It added a case for each, and each case fails when its part is removed.
- `tests/headless_test.cpp` covers the exit code of a report that cannot be written (decision 441). It fails without the flush.
- For the owner: the T23 tests load `field.map` from the locked folder of T22. PLAN 11 wants a map that several tickets share in `tests/support/maps/`. A move needs the unlock steps for T22 and T23.
- Windows not verified. Another compiler can give other stuck counts, because the matches are chaotic. The release job of the Windows workflow runs the smoke test.
- Decisions 429 to 441 are in `docs/DECISIONS.md`. 431 to 441 were night choices. The owner accepted them on 2026-12-31 (decision 665).
- The code: `src/app/headless.h` and `.cpp` are new. Changed: `app`, `match` and `options` in `src/app`, and `path_follower` in `src/bots`.
