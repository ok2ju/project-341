# T06 Player movement

Status: todo
Depends on: T05
Read: PLAN sections 3, 5, 6, 7, 8, 11

## Do

`World`, `MatchConfig` with the fields this ticket needs, `WorldState` with the PCG32 generator, `restoreState`, placing each active player on its spawn point, the movement tick, crouch, walk, footsteps, jump pads, the state hash, the validity check, the neutral `MatchConfig` helper in `tests/support/`.

## Test scenarios

Folder: tests/acceptance/T06-player-movement/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] every row in the section 6 test table.
- [ ] [test] An 18-unit step is climbed and a 19-unit step is not when walking.
- [ ] [test] A player holding forward walks up the north ramp and the south ramp onto the catwalks.
- [ ] [test] The jump pad rule in section 7 holds from all four sides of the pad.
- [ ] [test] Footsteps: one per 96 units above speed 160, none while walking or crouched.
- [ ] [test] 100,000 ticks of random input cause no invalid state; two equal runs give equal hashes; no allocation in `tick`.
- [ ] [test] `restoreState` then `tick` gives the same hash as the run the state came from.
- [ ] [manual] A call of `restoreState` added under `src/` fails `ctest`.
  - Command: _todo_

## Results

_commands run, output summary, commit_
