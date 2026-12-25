# T12 Base weapon and damage

Status: todo
Depends on: T10
Read: PLAN sections 5, 8

## Do

the weapon table with the base weapon row, firing, traces against hit volumes, hit zones, falloff, damage steps 1, 5 and 6 with the `shield` field, death, the kill and death counts, the `WeaponFire`, `Impact`, `Damage` and `Death` events. Damage steps 2 to 4 come with the first weapon or effect that uses them.

## Test scenarios

Folder: tests/acceptance/T12-base-weapon-and-damage/
Run: `ctest --preset debug -L T12-base-weapon-and-damage`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] hits to kill as one table: body, head and legs at close range, at `falloffStart`, halfway and at `falloffEnd`, each derived from one shot.
- [ ] [test] The head box is tested first; the leg split; crouched volumes.
- [ ] [test] A shield set through `restoreState` absorbs damage before health.
- [ ] [test] A shot passes through a teammate and hits the enemy behind.
- [ ] [test] Dead players are not hit.
- [ ] [test] Fire is ignored in `Freeze` and `RoundEnd`.
- [ ] [test] Killing the last enemy ends the round.
- [ ] [test] A kill counts for the attacker, and a death for the victim.

## Results

_commands run, output summary, commit_
