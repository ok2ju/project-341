# T20 Perception

Status: todo
Depends on: T18
Read: PLAN sections 5, 9

## Do

sight, hearing, memory, team knowledge, the "in a fight" state, the beliefs that tests can read.

## Test scenarios

Folder: tests/acceptance/T20-perception/
Run: `ctest --preset debug -L T20-perception`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] a bot has no belief about a silent enemy behind it or behind a wall.
- [ ] [test] Each sound except skill use, which T30 tests, is heard inside its radius and not outside; a walking or crouching enemy is not heard.
- [ ] [test] A heard position is within 64 units of the real one.
- [ ] [test] Memory expires at 5 s, and beliefs clear at round start.
- [ ] [test] A bot knows its teammates through walls; an enemy seen by one bot is not known to another.
- [ ] [test] A player is in a fight for 2 s after it deals or takes damage, and not after that.

## Results

_commands run, output summary, commit_
