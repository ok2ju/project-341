# T16 Headless matches

Status: todo
Depends on: T15
Read: PLAN sections 11

## Do

headless command, a `slow` match test with 8 bots for 75,000 ticks on 3 seeds that checks invalid state, kills and hashes.

PLAN lines outside section 12 that name T16, copied word for word:

- Section 11: Tests that run whole matches (T15, T16) carry the label `slow`. The debug preset skips them; the release preset runs them.
- Section 11: Timing checks (T04, T12, T16) run in release on the development Mac, and the result is recorded in the ticket. CI does not assert times.

## Do not

_None listed in PLAN section 12._

## Files expected to change

_None listed in PLAN section 12._

## Test scenarios

Folder: tests/acceptance/T16-headless-matches/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] no invalid state
  - Command: _todo_
- [ ] at least 20 kills in total per match
  - Command: _todo_
- [ ] equal seeds give equal hashes on the same build
  - Command: _todo_
- [ ] 99% of ticks at or under 1.0 ms in release on the development Mac
  - Command: _todo_

## Results

_commands run, output summary, commit_
