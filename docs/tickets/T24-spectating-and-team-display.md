# T24 Spectating and team display

Status: todo
Depends on: T15, T22
Read: PLAN sections 4, 9, 10

## Do

spectating, the fast-forward key, teammate markers through walls, the team health list, the scoreboard on Tab.

## Test scenarios

Folder: tests/acceptance/T24-spectating-and-team-display/
Run: `ctest --preset debug -L T24-spectating-and-team-display`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] the first spectated player is the escort, or the next living teammate in slot order when the escort is dead; the fire key cycles through living teammates only, in slot order; when the watched player dies, the view moves to the next one.
- [ ] [test] At 60 FPS or more, fast-forward runs four times the ticks and stops when the round ends.
- [ ] [test] The new HUD elements stay on screen at the four sizes of T15.

## Results

_commands run, output summary, commit_
