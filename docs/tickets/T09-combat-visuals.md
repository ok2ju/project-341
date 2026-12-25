# T09 Combat visuals

Status: todo
Depends on: T06, T08
Read: PLAN sections 10

## Do

robots, weapon view, item shapes, all effects in section 10.

## Do not

_None listed in PLAN section 12._

## Files expected to change

_None listed in PLAN section 12._

## Test scenarios

Folder: tests/acceptance/T09-combat-visuals/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] effects come only from `GameEvent`, except the rocket trail, which is drawn from `projectiles`
  - Command: _todo_
- [ ] 4096 particles cause no allocation
  - Command: _todo_
- [ ] the particle limit is never exceeded
  - Command: _todo_
- [ ] OWNER CHECK: hits and explosions are easy to read.

## Results

_commands run, output summary, commit_
