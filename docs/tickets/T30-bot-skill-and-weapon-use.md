# T30 Bot skill and weapon use

Status: todo
Depends on: T22, T27, T28
Read: PLAN sections 9, 14

## Do

the trigger routine, the skill-use chance, weapon choice by range, zoom use.

## Test scenarios

Folder: tests/acceptance/T30-bot-skill-and-weapon-use/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] each trigger that Bolt and Mast use, once true and once false.
- [ ] [test] The skill-use chance of each difficulty over 10,000 seeded draws, ±2 %.
- [ ] [test] The signature weapon inside its range, the base weapon outside it or without ammunition.
- [ ] [test] A skill row without a trigger fails a test.

## Results

_commands run, output summary, commit_
