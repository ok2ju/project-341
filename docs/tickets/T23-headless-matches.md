# T23 Headless matches

Status: todo
Depends on: T22
Read: PLAN sections 8, 11

## Do

the headless command and its report, a `slow` match test with 10 bots for 75,000 ticks on 3 seeds.

## Test scenarios

Folder: tests/acceptance/T23-headless-matches/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] `slow`: no invalid state; at least 20 kills in total and at least 5 rounds finished per run; equal seeds give equal hashes on the same build.
- [ ] [test] The report has every key of section 11.
- [ ] [manual] 99% of ticks at or under 1.0 ms in the `timing` preset.
  - Command: _todo_

## Results

_commands run, output summary, commit_
