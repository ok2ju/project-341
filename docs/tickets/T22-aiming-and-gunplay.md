# T22 Aiming and gunplay

Status: todo
Depends on: T13, T21
Read: PLAN sections 5, 8, 9, 11

## Do

turn limits, aim error, reaction time, head aim, recoil compensation, bursts, stopping to shoot, the reload rule, strafing, the headless match loop that its match test uses.

## Test scenarios

Folder: tests/acceptance/T22-aiming-and-gunplay/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] the turn speed never exceeds the limit of the difficulty.
- [ ] [test] A bot does not fire before its reaction time.
- [ ] [test] A bot with the base weapon fires only at speed 80 or under.
- [ ] [test] The reload rule.
- [ ] [test] `slow`: in 20 seeded headless matches with `--skill-a 5 --skill-b 1`, team A wins at least 18. **[draft D57]**

## Results

_commands run, output summary, commit_
