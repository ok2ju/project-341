# T15 Aiming and fighting

Status: todo
Depends on: T07, T14
Read: PLAN sections 9, 11

## Do

turn limits, aim error, reaction time, weapon choice, strafing, rocket leading, the headless match loop that its match test uses.

PLAN lines outside section 12 that name T15, copied word for word:

- Section 11: Tests that run whole matches (T15, T16) carry the label `slow`. The debug preset skips them; the release preset runs them.
- Section 11: Until T17 adds the menu, the game starts straight into a match set by these flags. Until T15, bot slots hold idle players that send empty commands.

## Do not

_None listed in PLAN section 12._

## Files expected to change

_None listed in PLAN section 12._

## Test scenarios

Folder: tests/acceptance/T15-aiming-and-fighting/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] turn speed never exceeds the skill limit
  - Command: _todo_
- [ ] in 20 seeded 1v1 headless matches of 75,000 ticks each, skill 5 has the higher score at least 18 times, and a tie does not count
  - Command: _todo_
- [ ] OWNER CHECK: skill 3 is a fair and believable opponent.

## Results

_commands run, output summary, commit_
