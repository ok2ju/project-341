# T44 Ramp freeze

Status: done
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
Run: `ctest --preset release -L T44-ramp-freeze` (also runs the two `slow` cases)

The criteria and the steps are those of the plan of this ticket. "Today" is the state before the code.

Base: cf9713e, 2026-12-27. Seven test cases in three test files and one helper header.

Today, in the repo: the program `T44-ramp-freeze` does not compile, in debug and in release. The
first compiler error of each of its three objects is
`ramps.h:53:73: error: no member named 'kTraceTouchDepth' in namespace 'p341'`. `plan.md` names
that symbol, so the red run is valid. `ctest` reports `T44-ramp-freeze.build (Failed)`.

The column "Today" below is the result of each case on cf9713e with the constant defined and the
rule missing. That is the state after step 1 of `plan.md`. It was measured twice in a scratch
build outside the repo (`-include` of a header with `kTraceTouchDepth = 0.01f`), with equal output
in both runs.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| `player_test.cpp` "touch start: a player just behind the slope plane walks up and down and along the ramp and jumps" (4 rows) | A1 | fails in every row: `invalid.count` is 25 (10 for the jump), the travel is 0, `jumpsOnFirstTick` is 0 | step 2 |
| `trace_test.cpp` "touch: a box just behind a plane touches the brush and a deeper box is inside it" (3 planes × 5 moves) | A2 | fails in the 9 rows that start at `S`: `startSolid` is true, fraction 0, zero normal. The 6 rows that start at `D` pass | step 2 |
| `slow_test.cpp` "freeze: random input for one player per ramp between posts causes no invalid tick" (8 seeds) | A3, case 1 | fails for every seed, see the ticks below | step 2 |
| `slow_test.cpp` "freeze: random input for ten players on one ramp with no post causes no invalid tick" (8 seeds) | A3, case 2 | fails for every seed, see the ticks below | step 2 |
| `trace_test.cpp` "touch: a player box that overlaps the moving box by half of the touch depth does not block" | R1, guard | passes. It fails (`move.player` is 5, fraction 0) when `PlaneSweep::add` at `src/sim/trace.cpp:45` reads `fromDistance >= -0.01f` for brushes and players alike | step 1, and always after it |
| `player_test.cpp` "touch start: a restored player is valid at the touch start and invalid at the deep start" | R2 | fails: `isValid` is false at `S`. The check at `D` passes | step 2 |
| `player_test.cpp` "touch start: a player just behind the slope plane is grounded and stands up" (2 rows) | R3 | fails: `grounded` is false in both rows, `crouched` stays true | step 2 |

The guard of R1 was broken on a copy of `trace.cpp` outside the repo, linked before `libsim.a`. No
file under `src/` changed.

### The slow cases

Both cases: 10 players (`teamSize` 5), 200,000 ticks per seed, random commands held for 1 to 125
ticks. Every 500 ticks each player goes back to its start, at rest. A seed stops at its first
invalid tick.

Case 1, `postField()`: ten ramps of 15 to 43 degrees, 320 × 320 units, nine posts and one player
on each.

| Seed | First invalid tick on cf9713e | Frozen slot | Depth behind the slope | Nearest other player |
|------|-------------------------------|-------------|------------------------|----------------------|
| 2 | 125,582 | 1 | 0.0000153 | 338 units |
| 9 | 87,276 | 1 | 0.0000153 | 266 units |
| 22 | 71,854 | 3 | 0.0000076 | 389 units |
| 26 | 15,149 | 1 | 0.0000153 | 253 units |
| 29 | 108,198 | 8 | 0.0000076 | 337 units |
| 34 | 104,730 | 9 | 0.0000305 | 405 units |
| 37 | 42,145 | 4 | 0.0000305 | 395 units |
| 55 | 938 | 7 | 0.0000076 | 334 units |

Each frozen player stands at the stop distance from a face of a post.

Case 2, `crowdField()`: one ramp of 30 degrees, no post, ten players that start 10 units apart.

| Seed | First invalid tick on cf9713e | Frozen slot | Depth behind the slope | Nearest other player |
|------|-------------------------------|-------------|------------------------|----------------------|
| 9 | 185,638 | 1 | 0.0000076 | 0.0314 units |
| 14 | 104,280 | 9 | 0.0000076 | 0.0312 units |
| 21 | 172,554 | 9 | 0.0000076 | 0.0312 units |
| 23 | 74,608 | 9 | 0.0000076 | 0.0312 units |
| 24 | 177,180 | 8 | 0.0000153 | 0.0312 units |
| 27 | 180,097 | 5 | 0.0000076 | 0.0158 units |
| 37 | 18,157 | 4 | 0.0000076 | 0.0313 units |
| 46 | 153,543 | 9 | 0.0000076 | 0.0312 units |

The search: seeds 1 to 60 of each case. 13 of 60 froze in case 1, 8 of 60 in case 2.

Time in release on the development Mac: one seed that runs all 200,000 ticks takes 0.9 s in case 1
and 0.7 s in case 2. So a green case takes about 7 s and 6 s. The limit is 30 s.

Not tested:
- A4 — the locked tests of T05, T06 and T07. It is the two `ctest` commands of `plan.md`, with no new test.
- A5 — `[manual]`, the timing command of `plan.md`.
- A start between 0.5 and 2 times the touch depth behind a plane. The tests hold no start at 0.01 itself.
- Ramps far from the origin. Every ramp of the tests lies within 1,024 units of it.
- No test proves that a slow case still brings the players to the second surface once the rule exists. The red run on cf9713e is the proof for today's maps.

## Acceptance checks

- [x] [test] A player restored with its box 0.005 units behind the plane of a ramp is not frozen: with forward held it moves up, down and along the ramp, and with jump it leaves the ramp. `isValid` is true after every tick.
  - Command: `ctest --preset debug -L T44-ramp-freeze` and `ctest --preset release -L T44-ramp-freeze`.
- [x] [test] `traceBox` from a start behind a plane by less than 0.01 units: into the brush gives fraction 0, the normal of the plane and `startSolid` false; away from the brush gives fraction 1. A deeper start gives the row "Start inside a brush".
  - Command: `ctest --preset debug -L T44-ramp-freeze` and `ctest --preset release -L T44-ramp-freeze`.
- [x] [test] `slow`: seeded random input for players on a ramp, once with a post and once with other players as the second surface, causes no invalid state. The seeds and the number of ticks are chosen so that the code without the rule fails.
  - Command: `ctest --preset release -L T44-ramp-freeze`.
- [x] [test] The locked tests of T05, T06 and T07 pass. If one asserts the old rule, stop and follow the unlock steps.
  - Command: `ctest --preset debug -L "T05-collision|T06-player-movement|T07-player-collision"`, and the same with `--preset release`.
- [x] [manual] Average trace under 5 µs in the `timing` preset, as in T05.
  - Command: `ctest --preset timing -L T05-collision -V`.
  - Pass: the line `average_trace_us=<value>` with a value under 5.0, and `100% tests passed`.

## Results

Run on the development Mac on 2026-12-27, before the commit. Windows: CI run on pull request #16, see below.

- Tests of the ticket: `ctest --preset debug -L T44-ramp-freeze` gave `100% tests passed out of 6`. `ctest --preset release -L T44-ramp-freeze` gave `100% tests passed out of 8`, with the two `slow` cases in 7.8 s and 5.8 s. No seed found an invalid tick.
- Before the rule, with only the constant `kTraceTouchDepth` added, `ctest --preset debug` failed in 4 of 160 tests. All 4 are tests of this ticket that `tests.md` expects to fail.
- The locked tests of T05, T06 and T07: `100% tests passed out of 64` in debug and `out of 66` in release. No locked test had to change.
- Trace time: three runs of `ctest --preset timing -L T05-collision -V` printed `average_trace_us` 0.197, 0.193 and 0.193, each with `100% tests passed out of 2`.
- All tests: `ctest --preset debug` gave `100% tests passed out of 160`, `ctest --preset release` gave `100% tests passed out of 165`. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- Windows CI: the owner reported on 2026-12-27 that all checks of pull request #16 are green (https://github.com/ok2ju/project-341/pull/16). Its last commit is 6384a75. Claude did not read the run, because `gh` failed in its sandbox.
- `git diff dd293f6 -- tests/acceptance/T44-ramp-freeze/` printed nothing.
- Commit: 6384a75 on branch `T44-ramp-freeze`, merged to `main` as 7af0cda (#16).
