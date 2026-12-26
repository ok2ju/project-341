# T44 Ramp freeze

Status: todo
Depends on: T07
Read: PLAN sections 5, 6, 7, 11

## Problem

A player that slides on a ramp can stop for good. It does not walk, jump or fall, and `isValid` is false.

How it happens:

1. A trace counts a hit only when the move crosses the plane (`PlaneSweep::add` in `src/sim/trace.cpp`). So a move may end nearer to the ramp than the stop distance of 0.03125, and a slide can use up the whole gap.
2. A second surface then stops a move. Its end is `from + fraction * (to - from)`, and rounding can put that point just behind the ramp plane.
3. Every later trace starts inside the brush, so `startSolid` is true. `slideMove` in `src/sim/move.cpp` then sets the velocity to zero, on every tick.

The rule is from T05 (7e99f2b). Before T07 the second surface was a wall or a post. Since T07 it can also be another player, so it can happen on an open ramp.

What was measured on 2026-12-26, in the review of T07, with random input in temporary programs that are deleted:

| Setup | Frozen players |
|-------|----------------|
| random ramps of 15 to 43 degrees, 4 players, no posts | 11 in 116M player-ticks |
| the same ramps with posts, before T07 | 3 in 79M player-ticks |
| the same ramps, no posts, no player collision | 0 in 101M player-ticks |
| `arena01`, with player collision | 0 in 120M moves. One run, not repeated |

The depth behind the plane was at most 0.00006 in the printed cases of the first two rows. Another run found 0.00012 on a map that lies about 3000 units from the origin. No case on `arena01` is known, and its ramps are not proven safe.

## Do

the rule of PLAN 7 for a box that is behind a plane of a brush by at most 0.01 units, in `traceBox` and `traceBoxBruteForce` (decision 218). The rules for player boxes do not change: a player that overlaps another player does not block.

No run has tested the rule or the value 0.01 yet. If the random input check still finds a frozen player with it, stop and ask the owner.

## Test scenarios

Folder: tests/acceptance/T44-ramp-freeze/
Run: `ctest --preset debug -L T44-ramp-freeze`
Run: `ctest --preset release -L T44-ramp-freeze` (also runs the `slow` case)

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] A player restored with its box 0.005 units behind the plane of a ramp is not frozen: with forward held it moves up, down and along the ramp, and with jump it leaves the ramp. `isValid` is true after every tick.
- [ ] [test] `traceBox` from a start behind a plane by less than 0.01 units: into the brush gives fraction 0, the normal of the plane and `startSolid` false; away from the brush gives fraction 1. A deeper start gives the row "Start inside a brush".
- [ ] [test] `slow`: seeded random input for players on a ramp, once with a post and once with other players as the second surface, causes no invalid state. The seeds and the number of ticks are chosen so that the code without the rule fails.
- [ ] [test] The locked tests of T05, T06 and T07 pass. If one asserts the old rule, stop and follow the unlock steps.
- [ ] [manual] Average trace under 5 µs in the `timing` preset, as in T05.
  - Command: `ctest --preset timing -L T05-collision`.
  - Pass: `100% tests passed`.

## Results

_commands run, output summary, commit_
