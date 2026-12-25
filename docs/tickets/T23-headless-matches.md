# T23 Headless matches

Status: todo
Depends on: T22
Read: PLAN sections 8, 9, 11

## Do

the headless command with the run over several matches, its report, a `slow` match test with 10 bots for 75,000 ticks on 3 seeds.

## Test scenarios

Folder: tests/acceptance/T23-headless-matches/
Run: `ctest --preset debug -L T23-headless-matches`, and `ctest --preset release -L T23-headless-matches` for the `slow` cases

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] `slow`, the smoke test of milestone 4: no invalid state; at least 20 kills in total and at least 5 rounds that gave a point per run; the stuck check of section 9 for 10 bots; equal seeds give equal hashes on the same build.
- [ ] [test] The report has every key of section 11.
- [ ] [manual] 99% of ticks at or under 1.0 ms in the `timing` preset.
  - Command: `ctest --preset timing -L T23-headless-matches -V`.
  - Pass: the 99 % tick time is 1.0 ms or less.

## Results

_commands run, output summary, commit_
