# T07 Player collision

Status: todo
Depends on: T06
Read: PLAN sections 5, 6, 7

## Do

movement against player boxes, standing on players, the rules that never create overlap, the rule for players that overlap anyway.

## Test scenarios

Folder: tests/acceptance/T07-player-collision/
Run: `ctest --preset debug -L T07-player-collision`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] one test for each rule under "Player collision", except teleports, knockback and pull.
- [ ] [test] On `boost01`, a player on a standing teammate's head reaches the top of the 96-high block with a jump; from the floor it does not.
- [ ] [test] The smoke test of milestone 2: 100,000 ticks of seeded random input for 10 players on `arena01` with the default config cause no invalid state and no new overlap; two equal runs give equal hashes.

## Results

_commands run, output summary, commit_
