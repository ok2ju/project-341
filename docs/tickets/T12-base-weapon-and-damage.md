# T12 Base weapon and damage

Status: todo
Depends on: T10
Read: PLAN sections 5, 8

## Do

the weapon table with the base weapon row, firing, traces against hit volumes, hit zones, falloff, the damage steps, death, the `WeaponFire`, `Damage` and `Death` events.

## Test scenarios

Folder: tests/acceptance/T12-base-weapon-and-damage/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] hits to kill as one table: body, head and legs at close range, at `falloffStart`, halfway and at `falloffEnd`.
- [ ] [test] The head box is tested first; the leg split; crouched volumes.
- [ ] [test] A shot passes through a teammate and hits the enemy behind.
- [ ] [test] Dead players are not hit.
- [ ] [test] Fire is ignored in `Freeze` and `RoundEnd`.
- [ ] [test] Killing the last enemy ends the round.

## Results

_commands run, output summary, commit_
