# T07 Player collision

Status: todo
Depends on: T06
Read: PLAN sections 5, 6, 7

## Do

movement against player boxes, standing on players, the rules that never create overlap, the rule for players that overlap anyway.

## Test scenarios

Folder: tests/acceptance/T07-player-collision/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] one test for each rule under "Player collision".
- [ ] [test] A player on a standing teammate's head reaches the top of a 96-high block with a jump; from the floor it does not.
- [ ] [test] 100,000 ticks of random input for 10 players cause no invalid state and no new overlap; two equal runs give equal hashes.

## Results

_commands run, output summary, commit_
