# T06 Player movement

Status: done
Depends on: T05
Read: PLAN sections 3, 5, 6, 7, 8, 11

## Do

`World`, `MatchConfig` with the fields this ticket needs, `WorldState` with the PCG32 generator, `restoreState`, `World::load` with its spawn-count error, placing each active player on its spawn point at load with team A on side 0, the movement tick, crouch, walk, the `Jump`, `Land`, `Footstep` and `JumpPad` events, the event list and its cap, jump pads, the state hash, the validity check, the neutral `MatchConfig` helper in `tests/support/`.

## Test scenarios

Folder: tests/acceptance/T06-player-movement/
Run: `ctest --preset debug -L T06-player-movement`
Run: `ctest --preset release -L T06-player-movement` (also runs the `slow` case of A8)

The column "Today" is the state before the code. The criteria are those of the plan of this ticket.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| table: every row of the PLAN 6 test table | A1, worry "landing jump" | fails: `sim/game_event.h` not found | step 4 |
| step: an 18-unit step is climbed and a 19-unit step is not | A2, worry "step" | fails: same | step 4 |
| ramp: a player walks up the north ramp and the south ramp of arena01 | A3, worry "ramp" | fails: same | step 4 |
| jump pad: the pad of arena01 puts a player to rest on the north shelf from three sides | A4, worry "shelf" | fails: same | step 5 |
| footstep: one per footstep distance above the walk speed and none with walk or crouch | A5 | fails: same | step 5 |
| load: a side with fewer spawn points than teamSize is an error | A6 | fails: same | step 2 |
| event: events above kMaxEvents are dropped and counted | A7 | fails: same | step 2 |
| random: 5000 ticks of random input stay valid and repeat and allocate nothing | A8, worry "hashes" | fails: same | step 6 |
| random: 100000 ticks of random input stay valid and repeat and allocate nothing (suite `slow`, release only) | A8, worry "hashes" | fails: same | step 6 |
| random: a restored state replays to the hash of the first run after every tick | A9 | fails: same | step 6 |
| load: the default config puts all 10 players on their spawn points of arena01 | R1 | fails: same | step 3 |
| load: the neutral config has slots 0 and 5 and its first tick moves nobody | R2 | fails: same | step 3 |
| load: solo needs one spawn point on side 0 only and ignores teamSize | R3 | fails: same | step 2 |
| load: a teamSize of 0 or 6 is an error and solo ignores it | R4 | fails: same | step 2 |
| load: a second load gives the state of a fresh world and the seed changes the hash | R5 | fails: same | step 3 |
| state: pcg32 gives the numbers of the reference generator | R6 | fails: `core/pcg32.h` not found | step 2 |
| state: the hash is FNV-1a 64 over the bytes of the state | R7 | fails: `core/pcg32.h` not found | step 3 |
| state: restoreState copies every byte and empties the event list | R8 | fails: `core/pcg32.h` not found | step 3 |
| state: the command of an inactive slot changes nothing | R9 | fails: `core/pcg32.h` not found | step 3 |
| state: isValid is false for NaN and a player in a wall and a player outside the map | R10 | fails: `core/pcg32.h` not found | step 2 |
| event: a jump emits one Jump and one Land with the player and the position | R11 | fails: `sim/game_event.h` not found | step 3 |
| crouch: forward and crouch hold the crouch speed with and without walk | R12 | fails: same | step 4 |
| crouch: a crouched player passes under a beam and stands up only past it | R13 | fails: same | step 4 |
| crouch: walk and crouch change nothing in the air | R14 | fails: same | step 3 |
| jump: a held jump button jumps once and with autoHop again after every landing | R15 | fails: same | step 3 |
| jump: a player on the floor that moves up is not grounded and emits no event | R16 | fails: same | step 3 |
| slope: a player slides off a steep slope and is grounded only on the floor | R17 | fails: same | step 4 |
| ramp: a player keeps the max speed on the middle half of the ramp | R18, worry "ramp" | fails: same | step 4 |
| wall: an airborne player slides along a wall and keeps the speed along it | R19, worry "wall" | fails: same | step 3 |
| wall: an airborne player stops in a corner and keeps falling | R20 | fails: same | step 3 |
| jump: air control turns the velocity toward the yaw and keeps the speed | R21 | fails: same | step 3 |
| jump pad: the velocity makes the target the top of the arc and the event comes once | R22 | fails: same | step 5 |
| wall: a grounded player that runs into a wall at 45 degrees slides along it | worry "wall" (no criterion) | fails: same | step 3 |

## Acceptance checks

- [x] [test] every row in the section 6 test table.
  - Command: `ctest --preset debug -L T06-player-movement`.
- [x] [test] An 18-unit step is climbed and a 19-unit step is not, on the ground.
  - Command: `ctest --preset debug -L T06-player-movement`.
- [x] [test] A player holding forward walks up the north ramp and the south ramp onto the catwalks.
  - Command: `ctest --preset debug -L T06-player-movement`.
- [x] [test] The jump pad rule in section 7 holds from the west, south and east sides of the pad.
  - Command: `ctest --preset debug -L T06-player-movement`.
- [x] [test] Footsteps: one per 96 units above speed 160, none while walk is held or the player is crouched, at any speed.
  - Command: `ctest --preset debug -L T06-player-movement`.
- [x] [test] `World::load` returns an error when a side has fewer spawn points than `teamSize`.
  - Command: `ctest --preset debug -L T06-player-movement`.
- [x] [test] Events above `kMaxEvents` in one tick are dropped and counted.
  - Command: `ctest --preset debug -L T06-player-movement`.
- [x] [test] 100,000 ticks of seeded random input cause no invalid state; two equal runs give equal hashes; no allocation in `tick`.
  - Command: `ctest --preset release -L T06-player-movement`. The debug preset runs 5,000 ticks.
- [x] [test] `restoreState` then `tick` gives the same hash as the run the state came from.
  - Command: `ctest --preset debug -L T06-player-movement`.
- [x] [manual] A call of `restoreState` added under `src/` fails `ctest`.
  - Command: `cp src/sim/world.cpp "$TMPDIR/world.cpp"`; append `namespace p341 { void probe(World &world) { world.restoreState(world.state()); } }` to `src/sim/world.cpp`; `ctest --preset debug -R '^check_includes$' --output-on-failure`; `cp "$TMPDIR/world.cpp" src/sim/world.cpp`. The file is untracked before the owner's commit, so a copy replaces `git checkout --` (decision 159).
  - Pass: non-zero exit, and the output names `restoreState`.

## Results

Run on the development Mac on 2026-12-26. Windows: CI run on pull request #10, see below.

- Tests of the ticket: `ctest --preset debug -L T06-player-movement` gave `100% tests passed out of 33`. `ctest --preset release -L T06-player-movement` gave `100% tests passed out of 34`, with the case of 100,000 ticks.
- `restoreState` under `src/`: `ctest` ended with exit code 8 and printed `src/sim/world.cpp:144: ... [only tests and tools may call restoreState]`. After the file was copied back, `check_includes` passed.
- Padding: with a `uint8_t` added as the last member of `WorldState`, the build of `p341_sim` failed with `padding size of 'p341::WorldState' with 7 bytes to alignment boundary [-Werror,-Wpadded]`. The file was copied back.
- The locked T05 tests: `ctest --preset debug -L T05-collision` gave `100% tests passed out of 15`.
- All tests: `ctest --preset debug` gave `100% tests passed out of 114`, `ctest --preset release` gave `100% tests passed out of 116`. No build printed a compiler warning.
- Tests outside the locked folder: `tests/move_test.cpp`, 17 cases, written after review rounds 1 and 2. They cover rules that the acceptance tests leave open: the landing of decision 211, the direction of each movement key, creases and the third plane, the conditions of a step, a jump right after the step onto a ramp, the footstep threshold, a fall onto a jump pad, a failed `load` and `isValid`. Not tested: that the clip limit of a slide move is exactly 4. The tests fail with a limit of 2 and pass with 3 or more.
- Footsteps "at any speed": the acceptance test does not reach a footstep above speed 160 with walk or crouch held. The case `move: walk and crouch are silent above the walk speed too` in `tests/move_test.cpp` does.
- `format-check` and the `lint` build: exit 0.
- Windows CI: run 51980064687 on commit c4efbbd is green for `windows-debug` and `windows-release` (https://github.com/ok2ju/project-341/actions/runs/51980064687). Each job configures, builds and runs `ctest`. `WorldState` compiles there with the MSVC warning `C4820` as an error, so it has no padding on Windows. Claude read the result of the jobs, not their logs.
- `git diff ea6ebc5 -- tests/acceptance/T06-player-movement/` printed nothing.
- Commit: c4efbbd on branch `T06-player-movement`, merged to `main` as c879347 (#10).
