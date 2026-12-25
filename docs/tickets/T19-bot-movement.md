# T19 Bot movement

Status: todo
Depends on: T18
Read: PLAN sections 5, 6, 7, 9

## Do

the path follower through `UserCmd` with its readable path, jumps, drops, the jump pad, the stuck rule, avoidance.

## Test scenarios

Folder: tests/acceptance/T19-bot-movement/
Run: `ctest --preset debug -L T19-bot-movement`, and `ctest --preset release -L T19-bot-movement` for the `slow` cases

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] the path follower reaches the zone, both lane points and both catwalks from every spawn point within 30 s each.
- [ ] [test] A path follower sidesteps a teammate inside its 48-unit trace, and steps out of the human's path strip at right angles.
- [ ] [test] A blocked path follower counts one stuck event, and its path changes.
- [ ] [test] `slow`: the stuck check of section 9 for 10 path followers.

## Results

_commands run, output summary, commit_
