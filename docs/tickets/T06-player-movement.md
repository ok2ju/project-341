# T06 Player movement

Status: todo
Depends on: T05
Read: PLAN sections 3, 5, 6, 7, 8, 11

## Do

`World`, `MatchConfig` with the fields this ticket needs, `WorldState` with the PCG32 generator, `restoreState`, `World::load` with its spawn-count error, placing each active player on its spawn point at load with team A on side 0, the movement tick, crouch, walk, the `Jump`, `Land`, `Footstep` and `JumpPad` events, the event list and its cap, jump pads, the state hash, the validity check, the neutral `MatchConfig` helper in `tests/support/`.

## Test scenarios

Folder: tests/acceptance/T06-player-movement/
Run: `ctest --preset debug -L T06-player-movement`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] every row in the section 6 test table.
- [ ] [test] An 18-unit step is climbed and a 19-unit step is not, on the ground.
- [ ] [test] A player holding forward walks up the north ramp and the south ramp onto the catwalks.
- [ ] [test] The jump pad rule in section 7 holds from the west, south and east sides of the pad.
- [ ] [test] Footsteps: one per 96 units above speed 160, none while walk is held or the player is crouched, at any speed.
- [ ] [test] `World::load` returns an error when a side has fewer spawn points than `teamSize`.
- [ ] [test] Events above `kMaxEvents` in one tick are dropped and counted.
- [ ] [test] 100,000 ticks of seeded random input cause no invalid state; two equal runs give equal hashes; no allocation in `tick`.
- [ ] [test] `restoreState` then `tick` gives the same hash as the run the state came from.
- [ ] [manual] A call of `restoreState` added under `src/` fails `ctest`.
  - Command: add a call of `World::restoreState` to a source file under `src/`; `ctest --preset debug`; `git checkout --` the file.
  - Pass: non-zero exit, and the output names `restoreState`.

## Results

_commands run, output summary, commit_
