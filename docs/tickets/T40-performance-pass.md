# T40 Performance pass

Status: todo
Depends on: T38, T39
Read: PLAN sections 1, 4, 11

## Do

benchmark mode that replays a seeded bot match, writes frame times to CSV and prints `frame_ms_p99`; fix the largest measured costs only.

## Test scenarios

none

## Acceptance checks

- [ ] [manual] benchmark numbers before and after are in the ticket, with the machine named, and the 99 % frame time after is not above the one before.
  - Command: `build/release/project341 --benchmark FILE`, before and after the work.
  - Pass: both `frame_ms_p99` values and the machine are in Results, and the value after is not above the value before.
- [ ] [manual] No gameplay test changes.
  - Command: `git diff --stat main -- tests/`, then `ctest --preset release`.
  - Pass: the diff is empty, and every test passes.

OWNER: name the benchmark seed and the tick count before the first measurement.

## Results

_commands run, output summary, commit_
