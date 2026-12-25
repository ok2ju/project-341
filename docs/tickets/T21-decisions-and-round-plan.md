# T21 Decisions and round plan

Status: todo
Depends on: T19, T20
Read: PLAN sections 7, 8, 9

## Do

goal scoring, the round plan, lane posts, claimed positions, the escort, the goal and the team data that tests can read.

## Test scenarios

Folder: tests/acceptance/T21-decisions-and-round-plan/
Run: `ctest --preset debug -L T21-decisions-and-round-plan`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] one test for each goal row except "Retreat to teammates", which T30 tests.
- [ ] [test] The 1.15 factor keeps the current goal against a score up to 15 % higher.
- [ ] [test] Every row of the round plan places exactly the bots it names.
- [ ] [test] No two bots claim one position.
- [ ] [test] The escort follows the human and holds within 256 units.
- [ ] [test] Equal seeds give equal plans.

## Results

_commands run, output summary, commit_
