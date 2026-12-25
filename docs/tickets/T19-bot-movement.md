# T19 Bot movement

Status: todo
Depends on: T18
Read: PLAN sections 5, 6, 7, 9

## Do

the path follower through `UserCmd`, jumps, drops, the jump pad, the stuck rule, avoidance.

## Test scenarios

Folder: tests/acceptance/T19-bot-movement/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] the path follower reaches the zone, both lane points and both catwalks from every spawn point within 30 s each.
- [ ] [test] A bot sidesteps a teammate in its way, and yields to the human.
- [ ] [test] A blocked bot counts one stuck event and picks a new path.
- [ ] [test] `slow`: the stuck check of section 9.

## Results

_commands run, output summary, commit_
