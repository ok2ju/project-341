# T22 Aiming and gunplay

Status: todo
Depends on: T13, T21
Read: PLAN sections 5, 8, 9, 11

## Do

turn limits, aim error, reaction time, head aim, recoil compensation, bursts, stopping to shoot, the reload rule, strafing, the bots wired into the game with the difficulty of each team passed to its `BotTeam`, the headless loop for one match that its match test uses.

## Test scenarios

Folder: tests/acceptance/T22-aiming-and-gunplay/
Run: `ctest --preset debug -L T22-aiming-and-gunplay`, and `ctest --preset release -L T22-aiming-and-gunplay` for the `slow` cases

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] the turn speed never exceeds the limit of the difficulty.
- [ ] [test] A bot does not fire before its reaction time.
- [ ] [test] A bot with the base weapon fires only at speed 80 or under.
- [ ] [test] The reload rule.
- [ ] [test] `slow`: in 20 headless matches with seeds 1 to 20, `roundsToWin` 4, difficulty 5 for team A and difficulty 1 for team B, team A wins at least 18.

## Results

_commands run, output summary, commit_
