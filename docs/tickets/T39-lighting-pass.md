# T39 Lighting pass

Status: todo
Depends on: T37
Read: PLAN sections 7, 10

## Do

the light list for the owner, shadow map, ambient light, point lights, quality levels low and high.

## Test scenarios

Folder: tests/acceptance/T39-lighting-pass/
Run: `ctest --preset debug -L T39-lighting-pass`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] low quality switches the shadow pass off.
- [ ] [manual] `project341 --ticks 1250` in a debug build, once with `--quality low` and once with `--quality high`, exits with code 0 and logs no `GL error` line.
  - Command: `build/debug/project341 --ticks 1250 --quality low`, then the same with `--quality high`.
  - Pass: both runs: exit code 0, and no log line contains `GL error`.

OWNER: approve the light list (positions, colours and radii) before the lights are built. It then goes into section 7 and into the values of T43.

## Results

_commands run, output summary, commit_
