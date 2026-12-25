# T30 Bot skill and weapon use

Status: todo
Depends on: T22, T27, T28
Read: PLAN sections 8, 9, 14

## Do

the trigger routine, the aim rules per delivery, the skill-use chance, weapon choice by range, zoom use.

## Test scenarios

Folder: tests/acceptance/T30-bot-skill-and-weapon-use/
Run: `ctest --preset debug -L T30-bot-skill-and-weapon-use`, and `ctest --preset release -L T30-bot-skill-and-weapon-use` for the `slow` cases

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] each trigger that Bolt and Mast use, once true and once false.
- [ ] [test] The skill-use chance of each difficulty over 10,000 seeded draws, ±2 percentage points.
- [ ] [test] The signature weapon inside its range, the base weapon outside it or without ammunition.
- [ ] [test] A skill row without a trigger fails a test.
- [ ] [test] A skill use is heard inside 600 units and not outside.
- [ ] [test] A bot at low health retreats to a living Mast on its team, and not with Bolt only.
- [ ] [test] `slow`, the smoke test of milestone 5: the match test of T23 with Bolt and Mast on both teams, in which a bot uses every skill of Bolt and Mast at least once.

## Results

_commands run, output summary, commit_
