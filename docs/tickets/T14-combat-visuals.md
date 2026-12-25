# T14 Combat visuals

Status: todo
Depends on: T08, T13
Read: PLAN sections 5, 10

## Do

box-built players in team colours with code-driven leg and torso motion, weapon view, tracers, sparks, hit flash, the death burst and the hidden model of a dead player, the particle pool, the camera drawn with `recoilOffset`.

## Test scenarios

Folder: tests/acceptance/T14-combat-visuals/
Run: `ctest --preset debug -L T14-combat-visuals`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] 4096 particles cause no allocation, and the particle limit is never exceeded.
- [ ] [test] Every effect of this ticket starts from a `GameEvent`.
- [ ] [manual] `project341 --ticks 1250` in a debug build exits with code 0 and logs no `GL error` line.
  - Command: `build/debug/project341 --ticks 1250`.
  - Pass: exit code 0, and no log line contains `GL error`.

## Results

_commands run, output summary, commit_
