# T32 Characters 3 to 6

Status: blocked
Depends on: T31
Read: PLAN sections 5, 6, 7, 8, 9, 10, 11, 14

## Do

Starts as `blocked`: the owner first approves the full rows of four more characters, the exact rules of the effects and weapon kinds they need, who a Protect area reaches with the `aim_point` and `around_self` deliveries, and whether a vision cloud blocks bot sight and the `cone` and `aim_ally` deliveries. All of it goes into section 14 and section 8. The unblock step copies the approved rows into T33 and gives both `--chars` lists of the match test.

the four rows, the new deliveries, effects and weapon kinds, the damage steps and the `held` rule where they are the first to use them, their visuals, sounds and bot triggers, bot use of the new weapon kinds.

## Test scenarios

Folder: tests/acceptance/T32-characters-3-to-6/
Run: `ctest --preset debug -L T32-characters-3-to-6`, and `ctest --preset release -L T32-characters-3-to-6` for the `slow` cases

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] one test for each new rule.
- [ ] [test] These table tests pass for all 6 characters: the target rule of T28 (Control skills do not affect teammates; Protect skills do not affect enemies), the head part and the skill row mapping of T29, and the trigger check of T30.
- [ ] [test] `slow`, the smoke test of milestone 6: the match test of T23 with all 6 characters.

## Results

_commands run, output summary, commit_
