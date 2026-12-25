# T34 Characters 7 to 12

Status: blocked
Depends on: T33
Read: PLAN sections 5, 6, 7, 8, 9, 10, 11, 14

## Do

Starts as `blocked`, like T32, for the last six characters. The unblock step copies the approved rows into T35 and gives both `--chars` lists of the match test.

the six rows, the new deliveries, effects and weapon kinds, the damage steps and the `held` rule where they are the first to use them, their visuals, sounds and bot triggers, bot use of the new weapon kinds.

## Test scenarios

Folder: tests/acceptance/T34-characters-7-to-12/
Run: `ctest --preset debug -L T34-characters-7-to-12`, and `ctest --preset release -L T34-characters-7-to-12` for the `slow` cases

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] one test for each new rule.
- [ ] [test] These table tests pass for all 12 characters: the target rule of T28 (Control skills do not affect teammates; Protect skills do not affect enemies), the head part and the skill row mapping of T29, and the trigger check of T30.
- [ ] [test] `slow`: the match test of T23 with all 12 characters.

## Results

_commands run, output summary, commit_
