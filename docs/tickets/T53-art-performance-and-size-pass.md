# T53 Art performance and size pass

Status: todo
Depends on: T48, T52, T55, T56, T57, T59, T60
Read: PLAN sections 1, 4, 10, 11

## Do

The benchmark of T40 on the last commit before T47 and on the current one; fix the largest measured costs only; the size of `assets/` and of the Windows zip.

Notes:

- Before milestone 8 the 99 % frame time on the development Mac was about 0.64 ms (decision 642). The target of section 1 is 4.17 ms on the owner's Windows PC, and the gate T54 checks it there.
- The textures are not compressed: about 5.6 MB of video memory for one 1024 × 1024 image with its mipmaps. When the measurement names this as a cost, compressed textures are in `docs/BACKLOG.md`.

## Test scenarios

none

## Acceptance checks

- [ ] [manual] Benchmark numbers before and after are in the ticket, with the machine named, and the 99 % frame time after is at or under 4.17 ms on the development Mac.
  - Command: `build/release/project341 --benchmark build/frames.csv`, on both commits
  - Pass: both `frame_ms_p99` values are in "Results", and the one after is at or under 4.17.
- [ ] [manual] `assets/` holds at most 96 MB, and the size of the Windows zip of the CI run is in the ticket.
  - Command: `du -sm assets`, and `gh run view` for the zip of the CI run
  - Pass: the first number is at or under 96, and both numbers are in "Results".
- [ ] [manual] No gameplay test changes.
  - Command: `git diff --stat <commit before T47> -- tests/acceptance/`
  - Pass: only the test folders of T47 to T52 and the files changed by their unlock steps appear.

OWNER: run the benchmark on the Windows PC before the gate.

## Results

_commands run, output summary, commit_
