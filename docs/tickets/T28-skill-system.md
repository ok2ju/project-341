# T28 Skill system

Status: todo
Depends on: T26
Read: PLAN sections 6, 7, 8, 14

## Do

the three skill buttons, skill rows, cooldowns, the deliveries and effects that Bolt and Mast use, effect storage, the `SkillUse` event, the reset at round start.

## Do not

build a delivery or an effect that no built character uses.

## Test scenarios

Folder: tests/acceptance/T28-skill-system/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] one test for each rule under "Skill mechanism".
- [ ] [test] One test for each delivery and each effect of the six skills, with the values of their rows.
- [ ] [test] Control skills do not affect teammates; Protect skills do not affect enemies.
- [ ] [test] A full area array blocks the skill and starts no cooldown.
- [ ] [test] No effect is left after a round start.
- [ ] [test] No allocation in `tick`; two equal runs give equal hashes.

## Results

_commands run, output summary, commit_
