# T07 Player collision

Status: done
Depends on: T06
Read: PLAN sections 5, 6, 7

## Do

movement against player boxes, standing on players, the rules that never create overlap, the rule for players that overlap anyway.

## Test scenarios

Folder: tests/acceptance/T07-player-collision/
Run: `ctest --preset debug -L T07-player-collision`
Run: `ctest --preset release -L T07-player-collision` (also runs the `slow` case of A3)

The column "Today" is the state before the code. The criteria are those of the plan of this ticket.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| trace move: a player box stops a trace like a brush of the same size | R1 | fails: `alive` is no member of `PlayerState` | step 3 |
| trace move: only another living player that is clear at the start stops a trace | R2, worry "dead player blocks" | fails: same | step 3 |
| block: a player that runs into an enemy or a teammate stops at its box | A1 P1, P2 first half, worries "inside each other", "pushed" | fails: same | step 4 |
| block: two players that run head-on into each other stop face to face | A1 P2 second half | fails: same | step 4 |
| block: a player that meets another player at 45 degrees slides along it and passes | A1 P3, worry "sticks" | fails: same | step 4 |
| block: players move in slot order against the current positions of the others | A1 P6, ADR 8 | fails: same | step 4 |
| block: players that overlap pass through each other until apart and block after | A1 P9, worry "locked together" | fails: same | step 4 |
| stand: a player that falls onto another player lands on its head and rests there | A1 P4, worry "landing" | fails: same | step 4 |
| stand: a player on the head of another player is not carried and falls when it leaves | A1 P5, worry "carried" | fails: same | step 4 |
| stand: a crouched player stays crouched while a player rests on its head | A1 P7, worry "stand-up" | fails: same | step 5 |
| stand: a jump pad flight that comes down on a player lands on its head | A1 P8, worry "landing" | fails: same | step 4 |
| alive: after load the active slots are alive and the inactive slots are not | R3 | fails: same | step 2 |
| alive: a dead player blocks nothing and tick leaves it alone | A1 P10, worry "dead player blocks" | fails: same | step 2 |
| boost: a jump reaches the block top of boost01 from the head of a teammate only | A2 | fails: same | step 4 |
| smoke: 5000 ticks of random input for 10 players stay valid and apart and repeat | A3, worries "inside each other", "hashes" | fails: same | step 6 |
| smoke: 100000 ticks of random input for 10 players stay valid and apart and repeat (suite `slow`, release only) | A3, worries "inside each other", "hashes" | fails: same | step 6 |

## Acceptance checks

- [x] [test] one test for each rule under "Player collision", except teleports, knockback and pull.
  - Command: `ctest --preset debug -L T07-player-collision`.
- [x] [test] On `boost01`, a player on a standing teammate's head reaches the top of the 96-high block with a jump; from the floor it does not.
  - Command: `ctest --preset debug -L T07-player-collision`.
- [x] [test] The smoke test of milestone 2: 100,000 ticks of seeded random input for 10 players on `arena01` with the default config cause no invalid state and no new overlap; two equal runs give equal hashes.
  - Command: `ctest --preset release -L T07-player-collision`. The debug preset runs 5,000 ticks.

## Results

Run on the development Mac on 2026-12-26. Windows: CI run on pull request #12, see below.

- Tests of the ticket: `ctest --preset debug -L T07-player-collision` gave `100% tests passed out of 16`. `ctest --preset release -L T07-player-collision` gave `100% tests passed out of 17`, with the case of 100,000 ticks.
- The locked tests of T05 and T06: `ctest --preset debug -L T05-collision` gave `100% tests passed out of 15`. `ctest --preset debug -L T06-player-movement` gave `100% tests passed out of 33`, and in release `out of 34`.
- All tests: `ctest --preset debug` gave `100% tests passed out of 135`, `ctest --preset release` gave `100% tests passed out of 138`. No build printed a compiler warning.
- `ctest --preset timing` gave `100% tests passed out of 8`. It ran because `traceBox` now shares its plane test with the player boxes.
- `format-check` and the `lint` build: exit 0.
- Windows CI: run 51988608818 on commit b737151 ended with `success` (https://github.com/ok2ju/project-341/actions/runs/51988608818). The workflow has the jobs `windows-debug` and `windows-release`, and each one configures, builds and runs `ctest`. Claude read the result of the run, not the jobs or their logs.
- Tests outside the locked folder: `tests/move_test.cpp` has five new cases. Two cover the order of hits at equal fractions and a stand-up while two players overlap. Three were written after review round 1: a trace that passes diagonally beside a player, a running jump that steps onto a player's head, and a stand-up under a dead player. Each of the three fails when the line that it covers is broken in a copy. Its helper `place` now sets `alive`, because it builds a new `PlayerState`. No assertion changed.
- `git diff ce4e81c -- tests/acceptance/T07-player-collision/` printed nothing.
- Commit: b737151 on branch `T07-player-collision`, merged to `main` as e02624a (#12).
